#!/usr/bin/env python3
"""The gate pool's watchdog: say what is about to stall it, before it does.

On the night of 2026-12-18 the Mac that runs the pool slept for ten hours with
gates waiting on it, the day before its VPN had cut it off from half the hosts,
and an expired AWS login was found only when a run failed. The monitors that
were there (hostwatch.py, poolaudit.py in ~/qlcconsole-tools) wrote it down and
nobody read it. This reads them too, and tells the owner. A LaunchAgent runs it
every 15 min on that Mac (install.sh; docs/dev/POOL_FAILURES.md has the whole
list of what can go wrong). It looks for:

  sleep     one of the owner's pool Macs with no permanent caffeinate service,
            any Mac running a gate that could fall asleep or is on battery
  network   pool addresses routed into a VPN, or hosts this Mac can't reach
            while another pool Mac can (a host that is just down: hostwatch.py)
  aws       the AWS login that starts the on-demand Linux host; that host
            running 30+ min with no gate
  github    the gh login
  memory    a Mac the pool skips (over half its RAM in swap, or too much lost to
            macOS's leaks: gate-mem.sh), or heading there within six hours
  disk      too little room for a gate's copy
  stalled   a running gate whose logs stopped growing
  queue     gates that have waited over an hour for a host
  dead      a host held by a gate whose process is gone; runs started here that
            vanished without a result (three or more at once)
  monitors  hostwatch.py or poolaudit.py not writing, or poolaudit.py saying
            the same thing for an hour
  quiet     the build host saw this Mac go quiet (quiet-watch.sh, there)

It fixes five things itself: starts this Mac's own caffeinate service again,
clears a dead gate's lock (gate-lock.sh's own rule: its process is gone),
stops the idle AWS host after taking its gate lock, and force-stops a leaking
Universal Control (macOS starts it again) on the Macs UC_RESTART= names in
poolwatch.conf, at 8 GB and at most once an hour each. With
NA_RESTART=newaudio there (empty: off) it also restarts newaudio when that Mac
has lost too much memory for a gate, nothing runs on it and nobody uses it
(due_restart); a note of it is put under "Whenever you like" for half a day. It
changes no host's settings. The rest becomes one bullet each under "Waiting on you" in
waiting.md ("- **Pool: ..."), after two bad checks in a row, gone after two good
ones, or after two hours in which the Mac could not be asked. A host in maint.txt
gets none, nor does one TRAVEL= names while it can't be reached; no other line of
that file is touched. It sends no messages or
notifications. Every change is a "WATCH <key> <text>" line in the events file.

  tools/poolwatch/poolwatch.py              check, fix, and update the files
  tools/poolwatch/poolwatch.py --dry-run    check and print; change nothing
  tools/poolwatch/poolwatch.py --presleep   the green/red list before leaving the
                                            pool overnight (make presleep);
                                            exit 1 when anything is red
  tools/poolwatch/poolwatch.py --self-test  on made-up hosts and files
"""
import argparse
import concurrent.futures
import fcntl
import json
import os
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOLS = os.path.expanduser("~/qlcconsole-tools")
# Defaults; OWN=, TRAVEL= and PEERS= in poolwatch.conf replace them, so another Mac can lead.
OWN = "ender,newaudio,evoms"      # the owner's Macs that stay awake for good
SWAP_PART = 0.5                   # of RAM, the line gate-pool.sh draws too
AWS_IDLE_S = 30 * 60              # its own idle stop is 15 min
CONFIRM = 2                       # checks in a row before something is news, or over
EXPIRE = 8                        # checks in a row that could not look before an ask is dropped (2 h)
STALL_S = 30 * 60                 # a gate's logs this long without a new line
QUEUE_S = 60 * 60                 # a run this long without a host
EVERY_S = 15 * 60                 # the LaunchAgent's interval


def room(m):
    """GB a host should have free. The build host's gate with both builds takes 7,
    and one already running has taken its share."""
    if m.get("os") != "Linux":
        return 15
    return 3 if any(r["state"] == "alive" for r in m["runs"].values()) else 8


LOST_KEEP_S = 2 * 3600            # how long a lost run stays on the list
LOST_MANY = 3                     # fewer at once: likely stopped on purpose
TRAVEL = "newaudio,evoms"         # laptops that go to the school
PEERS = "dink,val"                # who checks a route for this Mac, first one up
UC_MB = 2048                      # Universal Control: under 0.4 GB when it is well
UC_STOP_MB = 8192                 # force-stopped from here, where UC_RESTART= allows it
UC_GAP_S = 3600                   # at most once in this time on one Mac
WS_MB = 8192                      # WindowServer
RESTARTABLE = {"newaudio"}        # comes back by itself: no FileVault, logs in on its own
RESTART_GAP_S = 12 * 3600         # at most once in this time
RESTART_BACK_S = 20 * 60          # not back by then: an ask, at the next check
RESTART_LOCK = "poolwatch-restart"  # its gate lock's id; gate-lock.sh drops it after 15 min
RESTART_CLEAR = 0.15              # of RAM: still lost more than this after it, an ask
IDLE_S = 30 * 60                  # nobody at the keyboard this long
NOTE = "- **Pool note: "          # a report on /you, not an ask
MEM_AHEAD_S = 6 * 3600            # warn this long before the swap limit
MEM_NEAR = 2 / 3                  # of a memory line, however slow: a restart in the next days
PREFIX = "- **Pool: "
CAFF = "org.qlcconsole.caffeinate"
LIB = REPO + "/platforms/macos/"

# Runs on each host. Prints key=value lines and changes nothing.
PROBE = r"""
G="$HOME/gates"; now=$(date +%s); os=$(uname -s)
mt() { stat -c %Y "$1" 2>/dev/null || stat -f %m "$1" 2>/dev/null || echo 0; }
echo "os=$os"
if [ "$os" = Darwin ]; then
    echo "sleep=$(pmset -g | awk '$1=="sleep"{print $2; exit}')"
    echo "held=$(pmset -g assertions | grep -cE 'caffeinate\).*(PreventUserIdleSystemSleep|PreventSystemSleep)')"
    pmset -g batt | grep -q "'Battery Power'" && echo "battery=1" || echo "battery=0"
    u=$(id -u); s=no
    for d in gui user; do launchctl print $d/$u/org.qlcconsole.caffeinate 2>/dev/null | grep -q 'state = running' && s=yes; done
    echo "service=$s"
    gm_measure big | awk 'NR == 1 { print "swap=" $1; print "ram=" $2; print "leak=" $3; print "uc=" $4; next } { print }'
    echo "leakpct=$GM_LEAK_PCT"
    echo "boot=$(sysctl -n kern.boottime | sed -E 's/^.*{ sec = ([0-9]+).*/\1/')"
    echo "speed=$(pmset -g therm 2>/dev/null | awk '/CPU_Speed_Limit/{print $3}')"
else
    awk '/^MemTotal/{print "ram=" int($2/1024)}' /proc/meminfo
fi
free=$(df -Pk "$HOME" | awk 'NR==2{print int($4/1048576)}')
if [ "$os" = Darwin ]; then
    # macOS gives back purgeable space (its caches, iCloud copies) when a write needs it,
    # so count what it calls available for important use, as Finder does
    imp=$(osascript -l JavaScript -e 'ObjC.import("Foundation"); var k = "NSURLVolumeAvailableCapacityForImportantUsageKey";
        var v = $.NSURL.fileURLWithPath($.NSHomeDirectory()).resourceValuesForKeysError($([k]), null);
        v.isNil() ? "" : String(ObjC.unwrap(v.objectForKey(k)))' </dev/null 2>/dev/null)
    case "$imp" in ''|*[!0-9]*) ;; *) [ $((imp / 1073741824)) -gt "${free:-0}" ] && free=$((imp / 1073741824)) ;; esac
fi
echo "free=$free"
lock=$(sed -n 's/^id=//p' "$G/.gatelock/info" 2>/dev/null | head -n 1)
ids=$(for f in "$G"/*.running; do [ -e "$f" ] && basename "$f" .running; done)
for i in $(printf '%s\n' $lock $ids | sort -u); do
    p=$(cat "$G/$i.pid" 2>/dev/null); t=$(mt "$G/.gatelock/info")
    [ -e "$G/$i.running" ] && t=$(mt "$G/$i.running")
    if [ -z "$p" ]; then [ $((now - t)) -gt 900 ] && st=dead || st=starting
    elif ps -p "$p" >/dev/null 2>&1; then st=alive; else st=dead; fi
    n=0
    for f in "$G/$i.log" "$G/$i"/*.log "$G/$i"/build*/*.log; do
        [ -e "$f" ] || continue; m=$(mt "$f"); [ "$m" -gt "$n" ] && n=$m
    done
    [ "$n" -gt 0 ] && q=$((now - n)) || q=-1
    echo "run=$i $st $((now - t)) $q"
done
"""


def sh(args, stdin=None, timeout=25):
    """(exit code, output); 124 when it took too long."""
    try:
        p = subprocess.run(args, input=stdin, capture_output=True, text=True, timeout=timeout)
        return p.returncode, p.stdout + p.stderr
    except subprocess.TimeoutExpired:
        return 124, ""
    except OSError as e:
        return 127, str(e)


def rows_of(text):
    rows = [l.split() for l in text.splitlines()]
    return [r for r in rows if len(r) > 1 and not r[0].startswith("#")]


def read_conf(path, main_repo=None):
    """A conf file's rows. With main_repo, origin/main's copy of it there wins,
    so a host added on main is watched without installing again; a host only in
    our own copy is kept."""
    try:
        mine = rows_of(open(path, encoding="utf-8").read())
    except OSError:
        mine = []
    if main_repo:
        rc, out = sh(["git", "-C", main_repo, "show", "origin/main:platforms/macos/" + os.path.basename(path)])
        if rc == 0 and rows_of(out):
            main = rows_of(out)
            names = {r[0] for r in main}
            return main + [r for r in mine if r[0] not in names]
    return mine


def parse_probe(text):
    out = {"runs": {}, "big": []}
    for line in text.splitlines():
        k, eq, v = line.partition("=")
        v = v.strip()
        if not eq:
            continue
        if k == "run":
            f = v.split()
            if len(f) == 4:
                out["runs"][f[0]] = {"state": f[1], "age": int(f[2]), "quiet": int(f[3])}
        elif k == "big":
            mb, _, name = v.partition(" ")
            if mb.isdigit():
                out["big"].append((int(mb), name))
        elif k in ("leak", "uc", "leakpct", "sleep", "held", "ram", "swap", "free", "speed", "battery", "boot"):
            if v.isdigit():
                out[k] = int(v)
        elif k == "service":
            out[k] = v == "yes"
        elif k == "os":
            out[k] = v
    return out if "ram" in out else None


SSH = ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6"]


def probe(dest):
    lib = open(LIB + "gate-mem.sh", encoding="utf-8").read()
    if dest == "local":
        return parse_probe(sh(["bash", "-s"], lib + PROBE)[1])
    for d in dest.split(","):
        m = parse_probe(sh(SSH + [d, "bash -s"], lib + PROBE)[1])
        if m:
            return m
    return None


def address(dest):
    """The IP behind an ssh destination as this Mac resolves it, or None."""
    host = dest.split(",")[0].split("@")[-1]
    out = sh(["ssh", "-G", host], timeout=5)[1]
    m = re.search(r"^hostname (\S+)$", out, re.M)
    try:
        return socket.gethostbyname(m.group(1) if m else host)
    except OSError:
        return None


def interface(ip):
    m = re.search(r"interface: (\S+)", sh(["route", "-n", "get", ip], timeout=5)[1])
    return m.group(1) if m else ""


def check_network(down, via, helper, seen_by_helper):
    """down: {name: ip} that don't answer. via: {name: interface} of every host."""
    found = {}
    vpn = sorted(n for n, i in via.items() if re.match(r"(utun|ipsec|ppp)", i or ""))
    if vpn:
        found["vpn"] = (True, "the VPN has taken over the pool's network",
                        f"this Mac reaches {', '.join(vpn)} through it. Disconnect the VPN, or ask Claude for the route.")
    cut = sorted(n for n, ip in down.items() if ip in seen_by_helper and n not in vpn)
    if cut:
        found["cut-off"] = (True, f"this Mac can't reach {', '.join(cut)}",
                            f"{helper} can, so they are up and the route from this Mac is wrong. "
                            "Check its Wi-Fi network and VPN.")
    return found


def check_macs(macs, own):
    """{key: (needs the owner, title, text)}. macs: {name: probe or None}."""
    found = {}
    for name, m in macs.items():
        if not m:
            continue                # hostwatch.py says when a host is down
        alive = {g: r for g, r in m["runs"].items() if r["state"] == "alive"}
        if name in own and m.get("service") is False:
            found["sleep:" + name] = (
                True, f"{name} can fall asleep",
                "its permanent caffeinate service isn't running. Ask Claude to start it again.")
        elif alive and m.get("sleep") and not m.get("held"):
            found["sleep:" + name] = (
                True, f"{name} can fall asleep during a gate",
                f"it sleeps after {m['sleep']} idle minute(s) and nothing is keeping it awake.")
        if alive and m.get("battery"):
            found["battery:" + name] = (True, f"plug {name} in", "it is running a gate on its battery.")
        if "free" in m and m["free"] < room(m):
            found["disk:" + name] = (True, f"{name} is nearly full", f"{m['free']} GB free; a gate needs room for its copy.")
        if alive and 0 < m.get("speed", 100) < 60:
            found["hot:" + name] = (False, f"{name} is slowed by heat", f"its CPU is held at {m['speed']}% during a gate")
        for gate, r in m["runs"].items():
            if r["state"] == "dead":
                found[f"dead:{name}"] = (False, f"dead gate on {name}", f"{gate} has no process but still holds {name}")
            elif r["state"] == "alive" and r["quiet"] > STALL_S:
                found[f"stalled:{name}"] = (True, f"a gate on {name} has stopped moving",
                                            f"{gate[:12]} wrote nothing for {r['quiet'] // 60} min. Ask Claude to look.")
    return found


def lost(m):
    return m.get("leak", 0) + m.get("uc", 0)


def over(m):
    """Why the pool sends no gate to this Mac, or ''. The lines are gate-pool.sh's
    (swap) and gate-mem.sh's (memory macOS lost)."""
    ram = m.get("ram", 0)
    if ram and m.get("swap", 0) > ram * SWAP_PART:
        return f"{m['swap'] / 1024:.0f} GB of swap on {ram / 1024:.0f} GB of RAM"
    if ram and m.get("leakpct") and lost(m) > ram * m["leakpct"] / 100:
        return f"macOS has lost {lost(m) / 1024:.0f} of its {ram / 1024:.0f} GB"
    return ""


def holder(m):
    """What holds this Mac's memory and what clears it, in words."""
    if m.get("uc", 0) >= UC_MB and (m["uc"] >= m.get("leak", 0) or m.get("leak", 0) <= m.get("ram", 0) / 3):
        return (f"Universal Control (the shared mouse and keyboard) has leaked {m['uc'] / 1024:.0f} GB: "
                "restart the Mac, or ask Claude to force-stop it")
    if m.get("leak", 0) > m.get("ram", 0) / 3:
        return f"{m['leak'] / 1024:.0f} GB belongs to no program: restart the Mac"
    big = max(m.get("big") or [(0, "")])
    return f"The biggest program is {big[1]} at {big[0] / 1024:.0f} GB" if big[0] else "No one program stands out"


def check_memory(macs, seen, now, auto=()):
    """Over one of the pool's two memory lines, on the way there within
    MEM_AHEAD_S at the rate of the last hours, or one of macOS's own processes
    leaking. auto: where restart_uc() takes care of Universal Control."""
    found, hist = {}, seen.setdefault("mem", {})
    for name, m in macs.items():
        ram = (m or {}).get("ram", 0)
        if not ram or "swap" not in m:
            continue
        h = [x for x in hist.get(name, []) if now - x[0] <= 3 * 3600]
        if h and lost(m) + m["swap"] < (h[-1][1] + h[-1][2]) / 2:
            h = []                  # it was restarted
        hist[name] = h = h + [[now, m["swap"], lost(m)]]
        span = now - h[0][0]
        ahead, near = [], []
        for i, v, limit in ((1, m["swap"], ram * SWAP_PART), (2, lost(m), ram * m.get("leakpct", 0) / 100)):
            rate = (v - h[0][i]) / span if span >= 1800 else 0
            if limit and rate > 0 and v > limit / 3 and v + rate * MEM_AHEAD_S > limit:
                ahead.append(((limit - v) / rate / 3600, rate * 3600 / 1024))
            if limit and v > limit * MEM_NEAR:
                near.append((v / limit, "swap" if i == 1 else "lost memory", v, limit))
        cared = name in auto and m.get("uc", 0) >= UC_MB
        why = over(m)
        if why:
            found["memory:" + name] = (True, f"restart {name}, it is low on memory", f"{why}, so no gate goes there. {holder(m)}.")
        elif ahead and not cared:
            hours, rate = min(ahead)
            found["memory:" + name] = (True, f"{name} runs low on memory in about {max(1, round(hours))} h",
                                       f"It grows {rate:.1f} GB an hour; then no gate goes there. {holder(m)}.")
        elif near and not cared:
            _, what, v, limit = max(near)
            back = ("It comes back by itself." if name in RESTARTABLE
                    else "After a restart someone may have to log in or unlock it.")
            found["memory:" + name] = (True, f"restart {name} in the next few days",
                                       f"Its {what} is {v / 1024:.1f} GB; at {limit / 1024:.0f} GB no gate goes there. "
                                       f"{holder(m)}. {back}")
        elif m.get("uc", 0) >= UC_MB and not cared:
            found["memory:" + name] = (True, f"macOS is leaking memory on {name}", holder(m) + ".")
        else:
            for mb, what in m.get("big", []):
                if "WindowServer" in what and mb >= WS_MB:
                    found["memory:" + name] = (True, f"macOS is leaking memory on {name}",
                                               f"WindowServer holds {mb / 1024:.0f} GB: logging out or a restart clears it.")
    return found


def uc_due(macs, auto, seen, now):
    """The Macs whose Universal Control is to be force-stopped now."""
    tried = seen.setdefault("uc", {})
    return [n for n, m in macs.items() if m and n in auto and m.get("uc", 0) >= UC_STOP_MB
            and now - tried.get(n, {}).get("at", -UC_GAP_S) >= UC_GAP_S]


# killall's polite signal is ignored (2026-12-19); -9 is what works.
UC_STOP = r"""
old=$(pgrep -x UniversalControl | head -n 1)
[ -n "$old" ] || { echo "@@fail it was not running"; exit; }
killall -9 UniversalControl || { echo "@@fail killall did not work"; exit; }
for i in 1 2 3 4 5 6 7 8 9 10; do
    sleep 2; new=$(pgrep -x UniversalControl | head -n 1)
    [ -n "$new" ] && [ "$new" != "$old" ] && { echo "@@ok"; exit; }
done
echo "@@fail it did not come back"
"""


def restart_uc(dest, run=sh):
    """'' when it was stopped and came back, else what went wrong."""
    cmd = ["bash", "-s"] if dest == "local" else SSH + [dest, "bash -s"]
    line = ([l for l in run(cmd, UC_STOP, 45)[1].splitlines() if l.startswith("@@")] or ["@@fail no answer"])[-1]
    return "" if line == "@@ok" else line.replace("@@fail ", "")


def check_uc(macs, seen):
    """An ask for each Mac where the last force-stop failed, until it is well."""
    found, tried = {}, seen.get("uc", {})
    for n, t in tried.items():
        m = macs.get(n)
        if t.get("why") and m and 0 < m.get("uc", 0) < UC_STOP_MB:
            t["why"] = ""
        if t.get("why"):
            found["uc:" + n] = (True, f"Universal Control on {n} needs a look",
                                f"The watchdog force-stopped it because it was leaking, but {t['why']}. "
                                "The shared mouse and keyboard may not work there; restart that Mac.")
    return found


def due_restart(name, m, allowed, maint, runs, seen, now):
    """Whether to restart this Mac now, as (due, why not). It is wanted when the
    pool sends it no gate for the memory macOS lost (gate-mem.sh's line; not for
    swap or Universal Control alone, which have their own remedies)."""
    limit = m.get("ram", 0) * m.get("leakpct", 0) / 100 if m else 0
    if name not in allowed or name not in RESTARTABLE or name in maint or not limit or m.get("leak", 0) <= limit:
        return False, ""
    last = seen.get("restart", {}).get(name, {})
    if now - last.get("at", -RESTART_GAP_S) < RESTART_GAP_S:
        return False, "it was restarted less than 12 h ago"
    if not m.get("boot"):
        return False, "when it last started isn't known"
    if m["runs"]:
        return False, "a gate holds it"
    if any(r["host"] == name for r in runs.values()):
        return False, "a run is waiting for it"
    return True, ""


# Sent after gate-lock.sh. Everything is looked at again on the Mac itself, with
# its gate lock taken first, so that no gate starts under the restart.
RESTART = r"""
no() { gl_done "$ID"; echo "@@fail $1"; exit; }
got=$(gl_try "$ID" "$ID" | tail -n 1)
[ "$got" = "@@ok" ] || { echo "@@busy ${got#@@busy }"; exit; }
# A job on it says so with ~/qlcconsole-tools/busy.NAME holding when it will be done, in seconds since 1970 or as
# "YYYY-MM-DD HH:MM", this Mac's time. One that says neither counts for 12 h from when it was written.
for f in "$HOME"/qlcconsole-tools/busy.*; do
  [ -f "$f" ] || continue
  t=$(head -n 1 "$f" 2>/dev/null | tr -d '\r' | sed -E 's/^[[:space:]]+//; s/[[:space:]]+$//')
  case "$t" in
    ''|*[!0-9]*) u=$(date -j -f "%Y-%m-%d %H:%M:%S" "$(echo "$t" | sed -E 's/T/ /; s/^([0-9-]+ [0-9]+:[0-9]+)$/\1:00/')" +%s 2>/dev/null) ;;
    *) [ "${#t}" -eq 10 ] && u=$t || u="" ;;
  esac
  [ -n "$u" ] || u=$(( $(stat -f %m "$f" 2>/dev/null || date +%s) + 43200 ))
  [ "$u" -gt "$(date +%s)" ] && { gl_done "$ID"; echo "@@busy a job there says it is busy (${f##*/}) until $(date -r "$u" "+%a %H:%M")"; exit; }
done
[ "$(fdesetup isactive 2>/dev/null)" = false ] || no "its disk is locked with FileVault"
defaults read /Library/Preferences/com.apple.loginwindow autoLoginUser >/dev/null 2>&1 || no "it does not log in by itself"
pgrep -x qlcconsole >/dev/null && { gl_done "$ID"; echo "@@busy the app is open on it"; exit; }
idle=$(ioreg -c IOHIDSystem -r -d1 | sed -nE 's/.*"HIDIdleTime" = ([0-9]+).*/\1/p' | head -n 1)
[ -n "$idle" ] || no "whether someone uses it can't be read"
[ $((idle / 1000000000)) -ge "$IDLE" ] || { gl_done "$ID"; echo "@@busy someone is using it"; exit; }
sudo -n shutdown -r +1 >/dev/null 2>&1 || no "shutdown did not work"
echo "@@ok"
"""

# After it is back: the lock goes, and a gate can find its Qt.
RESTARTED = r"""
gl_done "$ID"
[ -f "$QT/lib/cmake/Qt6/Qt6Config.cmake" ] && echo "@@ok" || echo "@@fail its Qt is missing"
"""


def on_host(dest, script, run, **env):
    """The script's last @@ line, run on dest after gate-lock.sh's functions."""
    lock = open(LIB + "gate-lock.sh", encoding="utf-8").read()
    head = "".join(f"{k}={shlex.quote(str(v))}\n" for k, v in env.items())
    cmd = ["bash", "-s"] if dest == "local" else SSH + [dest.split(",")[0], "bash -s"]
    out = run(cmd, lock + "\n" + head + script, 60)[1]
    return ([l for l in out.splitlines() if l.startswith("@@")] or ["@@fail no answer"])[-1]


def restart_mac(name, dest, m, seen, now, run=sh):
    """(started, why not). Busy is no failure: the next check tries again."""
    line = on_host(dest, RESTART, run, ID=RESTART_LOCK, IDLE=IDLE_S)
    if line.startswith("@@busy"):
        return False, line[7:]
    seen.setdefault("restart", {})[name] = {"at": now, "boot": m["boot"], "lost": m["leak"],
                                            "state": "going" if line == "@@ok" else "failed", "why": line.replace("@@fail ", "")}
    return line == "@@ok", "" if line == "@@ok" else line.replace("@@fail ", "")


def check_restart(macs, dest, qt, seen, now, run=sh):
    """Follow up the last restart. Returns (asks, lines for the log). Not back in
    time, or back and still not well: an ask, until it is."""
    found, said = {}, []
    for name, t in seen.get("restart", {}).items():
        m = macs.get(name)
        if t["state"] == "going" and m and m.get("boot", 0) > t["boot"] + 60:   # setting the clock moves it a little
            line = on_host(dest[name], RESTARTED, run, ID=RESTART_LOCK, QT=qt.get(name, ""))
            if line == "@@fail no answer":
                continue            # still starting: looked at again next time
            left = m.get("leak", 0)
            t.update(state="back", back=now, left=left, why="" if line == "@@ok" else line.replace("@@fail ", ""))
            if left > m["ram"] * RESTART_CLEAR:
                t["why"] = f"it still misses {left / 1024:.0f} GB"
            said.append(f"{name}: restarted, {t['lost'] / 1024:.0f} GB lost before and {left / 1024:.1f} after"
                        + (f", but {t['why']}" if t["why"] else ""))
        if t["state"] == "going" and now - t["at"] >= RESTART_BACK_S:
            found["restart:" + name] = (True, f"{name} did not come back from its restart",
                                        "the watchdog restarted it because it was low on memory. Look at its screen, or hold its power button.")
        elif t["state"] == "failed" or (t["state"] == "back" and t["why"]):
            if m and t["state"] == "failed" and m.get("leak", 0) <= m["ram"] * m.get("leakpct", 0) / 100:
                t.update(state="back", why="")   # restarted by hand since
                continue
            found["restart:" + name] = (True, f"{name}'s own restart needs a look",
                                        f"the watchdog {'restarted it' if t['state'] == 'back' else 'tried to restart it'}, but {t['why']}.")
    for k in found:                 # said at once: 20 min have gone already
        e = seen.setdefault("problems", {}).setdefault(k, {"bad": 0, "open": False})
        e["bad"] = max(e["bad"], CONFIRM - 1)
    return found, said


def restart_notes(seen, now):
    """The report on /you: a restart that went well, for half a day."""
    return [f"{n} restarted itself at {time.strftime('%H:%M', time.localtime(t['at']))}:** it had lost "
            f"{t['lost'] / 1024:.0f} GB of memory and is taking gates again. Nothing to do."
            for n, t in seen.get("restart", {}).items()
            if t["state"] == "back" and not t["why"] and "back" in t and now - t["back"] < 12 * 3600]


def check_queue(ages):
    """ages: seconds each live ticket has waited."""
    late = [a for a in ages if a > QUEUE_S]
    if not late:
        return {}
    return {"queue": (True, f"{len(late)} check run(s) have waited over an hour for a free host",
                      f"the longest {max(late) / 3600:.1f} h. Ask Claude which hosts are out and why.")}


def tickets(dirs, now):
    ages = []
    for d in dirs:
        try:
            names = os.listdir(d)
        except OSError:
            continue
        for n in names:
            m = re.match(r"(\d+)-(\d+)$", n)
            if not m:
                continue
            try:
                os.kill(int(m.group(2)), 0)
            except ProcessLookupError:
                continue
            except OSError:
                pass
            ages.append(now - int(m.group(1)))
    return ages


def check_monitors(ages, audit_open, events, seen, now):
    """ages: {monitor: seconds since it last wrote}. audit_open: poolaudit.py's
    open findings; the ones that mean lost time, when they last an hour."""
    found = {}
    late = sorted(n for n, a in ages.items() if a is None or a > 20 * 60)
    if late:
        found["monitors"] = (True, f"{' and '.join(late)} stopped", "the pool's own monitor isn't writing. Ask Claude to fix it.")
    since = {k: t for k, t in seen.get("audit", {}).items() if k in audit_open}
    for k in audit_open:
        if re.match(r"(waiting-(?!auto-)|deadgate-|stuck-|idle$)", k):
            since.setdefault(k, now)
    seen["audit"] = since
    old = sorted(k for k, t in since.items() if now - t >= QUEUE_S)
    if old:
        text = next((l.split(f"AUDIT {old[0]} ", 1)[1].strip() for l in reversed(events) if f"AUDIT {old[0]} " in l), old[0])
        found["audit"] = (True, "the pool has been stuck for an hour",
                          text + (f" (and {len(old) - 1} more)" if len(old) > 1 else "") + ".")
    return found


def aws_ssh(spec, line):
    """ssh to the instance as gate-linux.sh does: through the first jump host
    that answers, its key known by the instance id."""
    f = spec.split(":")
    opt = ["-o", f"HostKeyAlias={f[2]}", "-o", "StrictHostKeyChecking=accept-new"]
    for j in (f[4].split(",") if len(f) > 4 else []):
        if sh(SSH + [j, "true"])[0] == 0:
            opt += ["-o", f"ProxyJump={j}"]
            break
    return SSH + opt + [f"{f[1]}@{line.split()[1]}"]


AWS_GATES = r"""
n=0; [ -d ~/gates/.gatelock ] && n=1
for f in ~/gates/*.pid; do p=$(cat "$f" 2>/dev/null) && [ -n "$p" ] && kill -0 "$p" 2>/dev/null && n=$((n + 1)); done
echo "gates=$n"
"""


def aws_gates(ssh):
    m = re.search(r"gates=(\d+)", sh(ssh + ["bash -s"], AWS_GATES)[1])
    return int(m.group(1)) if m else None


def stop_aws(spec, line):
    """Stop the idle instance, its gate lock first (under the id its own idle
    stop uses: the next boot drops it), so no gate can start under the stop."""
    ssh, f = aws_ssh(spec, line), spec.split(":")
    if aws_gates(ssh) != 0:
        return False
    lock = open(LIB + "gate-lock.sh", encoding="utf-8").read()
    if "@@ok" not in sh(ssh + ["bash -s"], lock + "\ngl_try idle-stop idle-stop\n")[1]:
        return False
    rc, _ = sh(["aws", "ec2", "stop-instances", "--instance-ids", f[2], "--region", f[3]], timeout=40)
    if rc != 0:
        sh(ssh + ["bash -s"], lock + "\ngl_done idle-stop\n")
    return rc == 0


def clear_dead(dest):
    """gate-lock.sh's own cleaning, for dead holders only: no age limit, and
    not its sweep of left-over test programs."""
    lock = open(LIB + "gate-lock.sh", encoding="utf-8").read()
    run = lock + "\ngl_reap() { :; }\nGL_MAX=999999999\ngl_holder\n"
    cmd = ["bash", "-s"] if dest == "local" else SSH + [dest.split(",")[0], "bash -s"]
    out = sh(cmd, run)[1]
    return [l[6:] for l in out.splitlines() if l.startswith("note: ")]


def start_caffeinate():
    t = f"gui/{os.getuid()}"
    plist = os.path.expanduser(f"~/Library/LaunchAgents/{CAFF}.plist")
    if sh(["launchctl", "print", f"{t}/{CAFF}"])[0] != 0:
        sh(["launchctl", "bootstrap", t, plist])
    sh(["launchctl", "kickstart", f"{t}/{CAFF}"])
    time.sleep(1)
    return "state = running" in sh(["launchctl", "print", f"{t}/{CAFF}"])[1]


def check_aws(name, state, gates, seen, now):
    """state: gate-ec2.sh's line. gates: how many it runs, None when unknown."""
    if state.startswith("unknown"):
        seen.pop("aws_idle", None)
        if "login expired" in state:
            return {"aws": (True, "sign in to AWS again",
                            f"run `aws login` in Terminal on this Mac. {name} can't start until then.")}
        return {}
    if not state.startswith("running") or gates:
        seen.pop("aws_idle", None)
        return {}
    if gates is None:
        return {}
    since = seen.setdefault("aws_idle", now)
    if now - since < AWS_IDLE_S:
        return {}
    return {"aws-idle": (True, f"{name} is running with nothing to do",
                         f"{int((now - since) / 60)} min with no gate, and it costs money. "
                         "It should have stopped itself after 15. Ask Claude to stop it.")}


def local_runs(ps):
    """{pid: {rev, host, repo}} for each pool run started on this Mac."""
    runs, parent = {}, {}
    for line in ps.splitlines():
        f = line.split(None, 2)
        if len(f) < 3 or not f[0].isdigit():
            continue
        parent[f[0]] = f[1]
        m = re.match(r"(?:/\S*/)?bash (\S+)/platforms/macos/gate-pool\.sh --host (\S+) --rev ([0-9a-f]{7,40})", f[2])
        if m:
            runs[f[0]] = {"repo": m.group(1), "host": m.group(2), "rev": m.group(3)[:12]}
    # A run works from its own snapshot copy: keep the client, not its children.
    return {p: r for p, r in runs.items() if parent.get(p) not in runs and "gate-pool-snap" not in r["repo"]}


def has_result(run):
    """True or False, None when this process may not look: macOS keeps a
    LaunchAgent out of an external disk unless the owner allows it."""
    d = os.path.join(run["repo"], "build-gate-logs")
    try:
        names = os.listdir(d)
    except PermissionError:
        return None
    except OSError:
        return False
    return any(n.startswith("pool-" + run["rev"]) and n.endswith(".txt")
               and os.path.getmtime(os.path.join(d, n)) >= run["first"] for n in names)


def check_runs(runs, seen, now, result=has_result):
    """A run seen here before, now gone, with no result written: it was lost.
    When the results can't be read, only if this Mac was away meanwhile."""
    away = now - seen.get("last", now) > 2.5 * EVERY_S
    known, lost = seen.get("runs", {}), seen.get("lost", {})
    for pid, r in known.items():
        same = runs.get(pid, {}).get("rev") == r["rev"]
        if same:
            continue
        done = result(r)
        if done is False or (done is None and away):
            lost[f"{r['rev']}-{pid}"] = {"host": r["host"], "at": now}
    back = {r["rev"] for r in runs.values()}
    lost = {k: v for k, v in lost.items() if now - v["at"] < LOST_KEEP_S and k.split("-")[0] not in back}
    seen["lost"] = lost
    seen["runs"] = {p: dict(r, first=known[p]["first"] if known.get(p, {}).get("rev") == r["rev"] else now)
                    for p, r in runs.items()}
    if len(lost) < LOST_MANY:
        return {}
    return {"lost": (True, f"{len(lost)} check runs ended without a result",
                     "this Mac slept, restarted or lost them. Ask Claude to start them again: "
                     + ", ".join(sorted(k.split("-")[0][:9] for k in lost)) + ".")}


def host_of(key):
    """The host a problem's key names ("memory:brm2"), else ''."""
    return key.split(":", 1)[1] if ":" in key else ""


def settle(found, seen, unknown=lambda k: False, at_once=("presleep", "quiet", "uc"), out=()):
    """Two bad checks in a row open a problem, two good ones close it; a check
    that could not look (unknown) changes nothing, until EXPIRE of them in a row
    drop it: a state file from another lead Mac kept "restart brm2" open on one
    that can't reach brm2 (2026-12-24). out: hosts nobody is to be asked about;
    theirs go at once. Returns (open, newly opened, closed)."""
    st, new, gone = seen.setdefault("problems", {}), [], []
    for k in [k for k in st if host_of(k) in out]:
        if st.pop(k)["open"]:
            gone.append(k)
    found = {k: v for k, v in found.items() if host_of(k) not in out}
    for k, (owner, title, body) in found.items():
        e = st.setdefault(k, {"bad": 0, "open": False})
        e.update(bad=e["bad"] + 1, good=0, blind=0, owner=owner, title=title, body=body)
        if not e["open"] and (e["bad"] >= CONFIRM or k in at_once):
            e["open"] = True
            new.append(k)
    for k in [k for k in st if k not in found]:
        if unknown(k):
            st[k]["blind"] = st[k].get("blind", 0) + 1
            if st[k]["blind"] >= EXPIRE and st.pop(k)["open"]:
                gone.append(k)
            continue
        st[k]["blind"] = 0
        st[k]["good"] = st[k].get("good", 0) + 1
        st[k]["bad"] = 0
        if not st[k]["open"] or st[k]["good"] >= CONFIRM:
            if st.pop(k)["open"]:
                gone.append(k)
    return {k: (e["owner"], e["title"], e["body"]) for k, e in st.items() if e["open"]}, new, gone


def not_asked(f):
    """Hosts the owner is not asked about: in maint.txt, or a travelling laptop
    that can't be reached (one that is here is watched like the rest)."""
    return set(f["maint"]) | {t for t in f["travel"] if not f["hosts"].get(t)}


def setting(path, key):
    try:
        for l in open(path, encoding="utf-8"):
            k, eq, v = l.split("#")[0].partition("=")
            if eq and k.strip() == key:
                return v.strip()
    except OSError:
        pass
    return ""


def session_runs(ps):
    """Runs started here that end when the Claude app closes their session."""
    parent, cmd = {}, {}
    for line in ps.splitlines():
        f = line.split(None, 2)
        if len(f) == 3 and f[0].isdigit():
            parent[f[0]], cmd[f[0]] = f[1], f[2]
    out = []
    for pid, r in local_runs(ps).items():
        q = parent.get(pid)
        while q and q not in ("0", "1"):
            if re.search(r"/\.claude/|claude-code|Claude\.app", cmd.get(q, "")):
                out.append(r["rev"][:9])
                break
            q = parent.get(q)
    return out


def presleep(f):
    """[(ok|warn|red, text)] from the facts main() gathered."""
    out = []
    now = f["now"]
    clock = lambda t: time.strftime("%H:%M", time.localtime(t))
    for name, m in f["hosts"].items():
        if name in f["maint"]:
            out.append(("warn", f"{name}: out for maintenance"))
            continue
        need = name in f["needed"]
        if not m:
            out.append(("red" if need else "warn", f"{name}: can't be reached from this Mac"))
            continue
        bad = []
        if m.get("os") == "Darwin":
            if m.get("sleep") and not m.get("service"):
                bad.append(f"will fall asleep after {m['sleep']} idle min")
            if m.get("battery"):
                bad.append("is on battery")
            if over(m):
                bad.append(f"is low on memory ({over(m)}), so no run goes there. {holder(m)}")
        if m.get("free", 99) < room(m) * (2 if m.get("os") == "Darwin" else 1):
            bad.append(f"has only {m['free']} GB free")
        out.append((("red" if need else "warn") if bad else "ok",
                    f"{name}: " + (", and ".join(bad) if bad else "awake, on power, "
                                   f"{m.get('free', '?')} GB free" if m.get("os") == "Darwin" else f"up, {m.get('free', '?')} GB free")))
        for gate, r in m["runs"].items():
            if r["state"] == "alive":
                end = now - r["age"] + 60 * f["minutes"].get(name, 30)
                out.append(("ok", f"   running {gate[3:12] if gate.startswith('lx-') else gate[:9]} since {clock(now - r['age'])}, "
                            + (f"done by about {clock(end)}" if end > now else "longer than usual")))
            elif r["state"] == "dead":
                out.append(("red", f"   {name} is held by a run that died ({gate[:12]})"))
    n = len(f["waiting"])
    if n:
        macs = max(1, sum(1 for h in f["needed"] if f["hosts"].get(h)))
        mins = -(-n // macs) * 30
        out.append(("ok", f"{n} run(s) waiting for a host; all started by about {clock(now + 60 * mins)}"))
    else:
        out.append(("ok", "no runs are waiting for a host"))
    for t in f["travel"]:
        if t in f["hosts"]:
            out.append(("warn", f"{t} may leave for school tomorrow: what it is running then is lost"))
    if f["session"]:
        out.append(("red", f"{len(f['session'])} run(s) end if the Claude app closes their session: {', '.join(f['session'])}"))
    if f["network"]:
        out += [("red", v[1]) for v in f["network"].values()]
    else:
        out.append(("ok", "this Mac's network routes reach the pool; no VPN in the way"))
    if f["aws"] is not None:
        a = f["aws"]
        if a.startswith("running"):
            out.append(("ok", "AWS is running a gate") if f["aws_gates"] else ("red", "AWS is running with no gate"))
        elif a.startswith("unknown"):
            out.append(("red", "AWS: " + a[8:]))
        else:
            out.append(("ok", f"AWS is {a}, and its sign-in works now (it can still run out overnight)"))
    out.append(("ok", "signed in to GitHub") if f["gh"] else ("red", "signed out of GitHub: run `gh auth login`"))
    b = f["beat"]
    if b is None or now - b > 2.5 * EVERY_S:
        out.append(("red", "the watchdog isn't running" if b is None else f"the watchdog last ran {int((now - b) / 60)} min ago"))
    else:
        out.append(("ok", f"the watchdog ran {int((now - b) / 60)} min ago"))
    return out


def update_waiting(text, items, link):
    """waiting.md with our bullets brought up to date, every other line as it was."""
    lines = [l for l in text.split("\n") if not l.startswith(PREFIX)]
    if not items:
        return "\n".join(lines)
    new = [f"{PREFIX}{title}:** {link + ' -- ' if link else ''}{body}" for _, title, body in items]
    head = next((i for i, l in enumerate(lines) if l.startswith("## Waiting on you")), None)
    if head is None:
        return "\n".join(["## Waiting on you", ""] + new + [""] + lines)
    at = head + 1
    while at < len(lines) and not lines[at].strip():
        at += 1
    if at == head + 1:
        new = [""] + new
    if at < len(lines) and lines[at].startswith("#"):
        new = new + [""]
    return "\n".join(lines[:at] + new + lines[at:])


def update_notes(text, notes):
    """waiting.md with our notes, under "Whenever you like": /you counts what is
    above that heading as asks."""
    lines = [l for l in text.split("\n") if not l.startswith(NOTE)]
    if not notes:
        return "\n".join(lines)
    new = [NOTE + n for n in notes]
    head = next((i for i, l in enumerate(lines) if l.startswith("## Whenever you like")), None)
    if head is None:
        return "\n".join(lines).rstrip("\n") + "\n\n## Whenever you like\n\n" + "\n".join(new) + "\n"
    at = head + 1
    while at < len(lines) and not lines[at].strip():
        at += 1
    return "\n".join(lines[:at] + ([""] if at == head + 1 else []) + new + lines[at:])


def write_if_changed(path, text):
    try:
        if open(path, encoding="utf-8").read() == text:
            return
    except OSError:
        pass
    os.makedirs(os.path.dirname(path), exist_ok=True)
    fd, tmp = tempfile.mkstemp(dir=os.path.dirname(path))
    with os.fdopen(fd, "w", encoding="utf-8") as f:
        f.write(text)
    os.chmod(tmp, 0o644)
    os.replace(tmp, path)


def heartbeat(dest, dry):
    """Tell the build host this Mac is up; returns what it noticed meanwhile."""
    cmd = ("mkdir -p ~/poolwatch && cd ~/poolwatch && { [ -s quiet.log ] && cat quiet.log; } ; "
           + ("true" if dry else "date +%s > beat; [ ! -s quiet.log ] || "
              "{ cat quiet.log >> quiet.old && : > quiet.log; }"))
    if dry:
        cmd = "cat ~/poolwatch/quiet.log 2>/dev/null; true"
    rc, out = sh(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6", dest, cmd])
    return [l for l in out.splitlines() if l.startswith("QUIET ")] if rc == 0 else []


def check_quiet(lines, seen, now):
    if lines:
        seen["quiet"] = {"text": lines[-1][6:], "at": now}
    q = seen.get("quiet")
    if not q or now - q["at"] > 12 * 3600:
        seen.pop("quiet", None)
        return {}
    return {"quiet": (True, "this Mac went quiet", f"{q['text']}. Runs it was managing may need starting again.")}


def self_test():
    bad = []

    def ok(cond, what):
        print(("ok - " if cond else "NOT OK - ") + what)
        if not cond:
            bad.append(what)

    mac = parse_probe("os=Darwin\nsleep=1\nheld=0\nbattery=1\nservice=no\nram=36864\nswap=19831\nfree=4\nleak=37700\nuc=8\nleakpct=75\n"
                      "big=3357 WindowServer\nrun=a-1 alive 600 2000\nrun=b-2 dead 9000 -1\nnoise\n")
    ok(mac["runs"]["a-1"] == {"state": "alive", "age": 600, "quiet": 2000} and mac["swap"] == 19831, "the probe's lines are read")
    ok(parse_probe("Permission denied") is None, "a host that doesn't answer is not judged")
    here = probe("local") if sys.platform == "darwin" else {"ram": 1, "leakpct": 1}
    ok(here and here.get("ram", 0) > 0 and here.get("leakpct", 0) > 0, "the real probe runs on this machine")
    f = check_macs({"ender": mac}, {"ender"})
    ok({"sleep:ender", "battery:ender", "disk:ender", "stalled:ender", "dead:ender"} <= set(f),
       "no caffeinate service, on battery, full disk, a silent gate, a dead one: all said")
    lin = {"os": "Linux", "free": 6, "runs": {}}
    ok("disk:bh" in check_macs({"bh": lin}, set()) and not check_macs({"bh": dict(lin, runs={"a": {"state": "alive", "age": 9, "quiet": 1}})}, set()),
       "a Linux host with 6 GB: too little for the next gate, enough for the one running")
    ok(check_macs({"ender": None}, {"ender"}) == {}, "an unreachable Mac is left to hostwatch")
    lap = {"sleep": 1, "held": 0, "service": False, "runs": {}}
    run = {"a": {"state": "alive", "age": 60, "quiet": 5}}
    ok(check_macs({"brm2": lap}, {"ender"}) == {}, "a work laptop with no gate may sleep")
    ok("sleep:brm2" in check_macs({"brm2": dict(lap, runs=run)}, {"ender"}), "not during a gate")
    ok(check_macs({"brm2": dict(lap, held=1, runs=run)}, {"ender"}) == {}, "unless caffeinate holds it")

    f = check_memory({"ender": mac}, {}, 0)
    ok("restart ender" in f["memory:ender"][1] and "belongs to no program" in f["memory:ender"][2], "over half the RAM in swap, and whose it is")
    m = {"ram": 36864, "swap": 9000, "leak": 28000, "uc": 8, "leakpct": 75, "big": []}
    ok("has lost 27 of its 36 GB" in check_memory({"x": m}, {}, 0)["memory:x"][2], "over the limit before the swap is")
    ok(over(dict(m, leak=27000)) == "" and over(dict(m, leak=27000, uc=900)) != "", "both leaks count together")
    brm2 = {"ram": 49152, "swap": 10298, "leak": 2000, "uc": 11264, "leakpct": 75, "big": []}
    ok("Universal Control" in check_memory({"brm2": brm2}, {}, 0)["memory:brm2"][2], "Universal Control leaking, far from the limit")
    ok("force-stop" in check_memory({"brm2": dict(brm2, leak=9000, uc=5000)}, {}, 0)["memory:brm2"][2], "...said with the remedy, though more is lost elsewhere")
    ok(check_memory({"brm2": dict(brm2, uc=5000)}, {}, 0, {"brm2"}) == {}, "no ask where the watchdog takes care of it")
    s = {}
    ok(uc_due({"brm2": dict(brm2, uc=8000), "evoms": brm2}, {"brm2"}, s, 9000) == [], "not under 8 GB, nor on a Mac it isn't allowed on")
    ok(uc_due({"brm2": brm2, "dink": None}, {"brm2", "dink"}, s, 9000) == ["brm2"], "due over 8 GB")
    ok(uc_due({"brm2": brm2}, set(), s, 9000) == [], "the empty setting is off")
    s["uc"]["brm2"] = {"at": 9000, "why": ""}
    ok(uc_due({"brm2": brm2}, {"brm2"}, s, 9900) == [] and uc_due({"brm2": brm2}, {"brm2"}, s, 12600) == ["brm2"], "once an hour at most")
    ok(check_uc({"brm2": brm2}, s) == {}, "one that worked is no ask")
    ok(restart_uc("x", lambda *a: (0, "@@ok\n")) == "" and restart_uc("x", lambda *a: (255, "")) == "no answer", "its result is read")
    s["uc"]["brm2"]["why"] = "it did not come back"
    ok("uc:brm2" in check_uc({"brm2": dict(brm2, uc=0)}, s) and "uc:brm2" in check_uc({"brm2": None}, s), "one that failed is, while it is gone")
    ok(check_uc({"brm2": dict(brm2, uc=6)}, s) == {}, "until it runs again")
    s = {}
    calm = {"ram": 36864, "swap": 0, "leak": 20000, "uc": 8, "leakpct": 75, "big": []}
    ok(check_memory({"x": dict(calm, leak=15000)}, {}, 0) == {}, "half its limit lost, not growing: fine")
    f = check_memory({"x": calm}, s, 0)["memory:x"]
    ok("in the next few days" in f[1] and "lost memory is 19.5 GB; at 27 GB" in f[2] and "unlock" in f[2],
       "two thirds of it, however slow: a restart in the next days, and who may have to be there")
    ok("by itself" in check_memory({"newaudio": calm}, {}, 0)["memory:newaudio"][2], "...not for one that comes back alone")
    ok("swap is 12.7 GB; at 18 GB" in check_memory({"x": dict(calm, leak=0, swap=13000)}, {}, 0)["memory:x"][2], "swap the same")
    ok("in about 4 h" in check_memory({"x": dict(calm, leak=21500)}, s, 3600)["memory:x"][1], "1.5 GB an hour: warned ahead")
    ok(check_memory({"x": dict(calm, leak=4000)}, s, 7200) == {} and len(s["mem"]["x"]) == 1, "a restart starts it again")

    na = {"ram": 24576, "swap": 0, "leak": 19000, "uc": 6, "leakpct": 75, "big": [], "runs": {}, "boot": 1000}
    due = lambda m=na, allowed={"newaudio"}, maint=(), runs={}, seen={}, name="newaudio": due_restart(name, m, allowed, maint, runs, seen, 90000)
    ok(due() == (True, ""), "newaudio over its memory limit, with nothing on it: to be restarted")
    ok(due(allowed=set()) == (False, "") and due(name="dink", allowed={"dink"}) == (False, ""), "the empty setting is off, and no other Mac is ever restarted")
    ok(not due(dict(na, leak=18000))[0] and not due(dict(na, leak=9000, uc=12000))[0] and not due(dict(na, leak=0, swap=20000))[0],
       "not under the limit, nor for Universal Control or swap")
    ok(not due(maint={"newaudio"})[0] and not due(None)[0], "not in maintenance, nor when it doesn't answer")
    ok(due(dict(na, runs={"a": {"state": "alive"}}))[1] == "a gate holds it" and due(dict(na, runs={"a": {"state": "starting"}}))[1] == "a gate holds it"
       and due(runs={"1": {"host": "newaudio"}})[1] == "a run is waiting for it" and due(runs={"1": {"host": "auto"}})[0],
       "not with a gate on it, nor one waiting for it")
    ok(not due(seen={"restart": {"newaudio": {"at": 90000 - 11 * 3600}}})[0] and due(seen={"restart": {"newaudio": {"at": 90000 - 12 * 3600}}})[0], "once in 12 hours")

    # The script itself, on a scratch home with stand-ins for what it calls.
    if sys.platform == "darwin":
        with tempfile.TemporaryDirectory() as d:
            os.makedirs(d + "/bin")

            def fake(name, body):
                with open(f"{d}/bin/{name}", "w") as fh:
                    fh.write("#!/bin/bash\n" + body + "\n")
                os.chmod(f"{d}/bin/{name}", 0o755)

            def real(args, stdin=None, timeout=25):
                e = dict(os.environ, HOME=d, PATH=d + "/bin:/usr/bin:/bin:/usr/sbin:/sbin")
                p = subprocess.run(args, input=stdin, capture_output=True, text=True, timeout=timeout, env=e)
                return p.returncode, p.stdout + p.stderr

            lock, calls = d + "/gates/.gatelock", lambda: open(d + "/calls").read() if os.path.exists(d + "/calls") else ""
            idle = lambda sec: fake("ioreg", f"echo '  \"HIDIdleTime\" = {sec}000000000'")
            fake("sudo", f'echo "$*" >> {d}/calls; exit $(cat {d}/rc 2>/dev/null || echo 0)')
            fake("fdesetup", "echo false")
            fake("defaults", "echo me")
            fake("pgrep", "exit 1")
            idle(7200)
            s = {}
            go = lambda: restart_mac("newaudio", "local", na, s, 5000, real)
            fake("pgrep", "echo 1")
            ok(go() == (False, "the app is open on it") and not s and not os.path.exists(lock), "the app is open: not now, and the lock is let go")
            fake("pgrep", "exit 1")
            idle(60)
            ok(go() == (False, "someone is using it") and not s and not os.path.exists(lock), "nor with someone at it")
            idle(7200)
            os.makedirs(d + "/qlcconsole-tools")
            mark, hm = d + "/qlcconsole-tools/busy.take", lambda t: time.strftime("%Y-%m-%d %H:%M", time.localtime(t))

            def busy(text, path=mark, old=0):
                with open(path, "w") as fh:
                    fh.write(text)
                os.utime(path, (time.time() - old,) * 2)
                yes, why = go()
                held = not yes and "(" + os.path.basename(path) + ")" in why and not s and not os.path.exists(lock) and calls() == ""
                if not held:            # let through: undo it for the next one
                    s.clear()
                    for f in (lock + "/info", d + "/calls"):
                        if os.path.exists(f):
                            os.remove(f)
                    if os.path.isdir(lock):
                        os.rmdir(lock)
                return held

            soon, past = time.time() + 3600, time.time() - 120
            ok(busy(f"{int(soon)}\n") and busy(hm(soon)) and busy(hm(soon) + ":30\n") and busy(hm(soon).replace(" ", "T")), "nor while a job's busy marker has time left, however it is written")
            ok(not busy(f"{int(past)}\n") and not busy(hm(past)), "a marker whose time is over holds nothing up")
            ok(busy("") and busy("until lunch") and busy("99") and not busy("until lunch", old=13 * 3600), "one that can't be read counts for 12 hours")
            with open(mark, "w") as fh:
                fh.write(f"{int(past)}")
            ok(busy(f"{int(soon)}", d + "/qlcconsole-tools/busy.video take"), "one live marker among old ones is enough")
            shutil.rmtree(d + "/qlcconsole-tools")
            os.makedirs(lock)
            with open(lock + "/info", "w") as fh:
                fh.write(f"id=g1\nsha=abc\nsince={int(time.time())}\nfrom=x\n")
            ok(go()[0] is False and not s and os.path.exists(lock), "nor under a gate's lock, which stays")
            os.remove(lock + "/info")
            os.rmdir(lock)
            fake("fdesetup", "echo true")
            ok("FileVault" in go()[1] and not os.path.exists(lock) and s["restart"]["newaudio"]["state"] == "failed", "never with FileVault on")
            fake("fdesetup", "echo false")
            fake("defaults", "exit 1")
            ok("log in by itself" in go()[1], "nor when it would stop at the login")
            fake("defaults", "echo me")
            ok(calls() == "", "none of these called shutdown")
            with open(d + "/rc", "w") as fh:
                fh.write("1")
            ok(go() == (False, "shutdown did not work") and not os.path.exists(lock), "a shutdown that failed gives the lock back")
            os.remove(d + "/calls")
            os.remove(d + "/rc")
            ok(go() == (True, "") and calls() == "-n shutdown -r +1\n" and RESTART_LOCK in open(lock + "/info").read(), "it restarts in a minute, holding the gate lock")
            os.makedirs(d + "/qt/lib/cmake/Qt6")
            open(d + "/qt/lib/cmake/Qt6/Qt6Config.cmake", "w").close()
            back = {"newaudio": dict(na, leak=300, boot=5100)}
            asks, said = check_restart(back, {"newaudio": "local"}, {"newaudio": d + "/qt"}, s, 5900, real)
            ok(asks == {} and "19 GB lost before and 0.3 after" in said[0] and not os.path.exists(lock), "back and well: logged, its lock let go")
    home, t0 = {"newaudio": "x"}, {"at": 5000, "boot": 1000, "lost": 19000, "state": "going", "why": ""}
    well = lambda *a: (0, "@@ok\n")
    s = {"restart": {"newaudio": dict(t0)}}
    ok(check_restart({"newaudio": None}, home, {}, s, 5900, well) == ({}, []), "15 min away: nothing yet")
    f, _ = check_restart({"newaudio": None}, home, {}, s, 6800, well)
    ok("did not come back" in f["restart:newaudio"][1] and "restart:newaudio" in settle(f, s)[0], "not back after 20: an ask, at once")
    ok(check_restart({"newaudio": dict(na, leak=0)}, home, {}, s, 6800, well)[0] != {}, "answering without having restarted is not back")
    ok(check_restart({"newaudio": dict(na, boot=1003)}, home, {}, s, 6800, well)[0] != {}, "nor is a clock set by a few seconds")
    ok(restart_notes(s, 6800) == [], "and no note yet")
    f, said = check_restart({"newaudio": dict(na, leak=100, boot=6900)}, home, {}, s, 7700, well)
    ok(f == {} and len(said) == 1 and check_restart({"newaudio": dict(na, leak=100, boot=6900)}, home, {}, s, 8600, well) == ({}, []), "back late: well, and said once")
    ok("Nothing to do" in restart_notes(s, 8600)[0] and restart_notes(s, 7700 + 12 * 3600) == [], "a note for half a day")
    s = {"restart": {"newaudio": dict(t0)}}
    f, _ = check_restart({"newaudio": dict(na, leak=9000, boot=5100)}, home, {}, s, 5900, well)
    ok("still misses 9 GB" in f["restart:newaudio"][2] and restart_notes(s, 5900) == [], "back with the memory still gone: an ask, no note")
    s = {"restart": {"newaudio": dict(t0)}}
    f, _ = check_restart({"newaudio": dict(na, leak=100, boot=5100)}, home, {}, s, 5900, lambda *a: (0, "@@fail its Qt is missing\n"))
    ok("Qt is missing" in f["restart:newaudio"][2], "back without its Qt: an ask")
    text = "## Waiting on you\n\n- **Publish:** x\n\n## Whenever you like (not urgent)\n\n- **Other:** y\n"
    up = update_notes(text, ["newaudio restarted:** z"])
    ok(up.index("Whenever") < up.index("Pool note") < up.index("Other") and update_notes(up, ["newaudio restarted:** z"]) == up, "the note goes under Whenever you like, once")
    ok(update_notes(up, []) == text and NOTE in update_waiting(up, [], ""), "and goes away by itself, not with the asks")

    ok("vpn" in check_network({}, {"val": "utun4", "dink": "en0"}, None, set()), "a pool address routed into a VPN")
    f = check_network({"evoms": "1.2.3.4", "pi": "1.2.3.5"}, {"evoms": "en0"}, "dink", {"1.2.3.4"})
    ok(list(f) == ["cut-off"] and "pi" not in f["cut-off"][1], "reachable from dink only: the route, not the host")

    ok("aws" in check_aws("aws", "unknown the AWS login expired: run 'aws login'", None, {}, 0), "expired login")
    s = {}
    ok(check_aws("aws", "running 1.2.3.4", 0, s, 1000) == {}, "AWS with no gate: not at once")
    ok("aws-idle" in check_aws("aws", "running 1.2.3.4", 0, s, 1000 + AWS_IDLE_S), "after 30 min")
    ok(check_aws("aws", "running 1.2.3.4", 1, s, 9999) == {} and "aws_idle" not in s, "a gate resets it")
    ok(check_aws("aws", "stopped", None, {}, 0) == {}, "stopped is fine")
    up, d = {"dink": {"ram": 1}, "val": {"ram": 1}}, {"dink": "local", "val": "val"}
    ok(pick_helper(up, d, ["dink", "val"]) == "val" and pick_helper(up, {}, ["dink", "val"]) == "dink",
       "a route is checked from another Mac, never this one")

    ok(check_queue([60, 3000]) == {} and "1.5 h" in check_queue([60, 5400])["queue"][2], "a run over an hour without a host")
    s = {}
    ok("monitors" in check_monitors({"hostwatch": 60, "poolaudit": 9999}, [], [], s, 0), "a monitor that stopped writing")
    ev = ["2026-12-18 22:36 AUDIT idle 4/8 hosts idle for 20 min"]
    fresh = {"hostwatch": 60}
    ok(check_monitors(fresh, ["idle", "idle-dink", "waiting-auto-x"], ev, s, 0) == {}, "its findings are not news at once")
    f = check_monitors(fresh, ["idle", "idle-dink", "waiting-auto-x"], ev, s, 3700)
    ok("4/8 hosts idle" in f["audit"][2] and "more" not in f["audit"][2], "after an hour the ones that cost time are")

    ps = ("10 1 caffeinate -ims bash /x/run.sh --rev abcdef012345\n"
          "11 10 /bin/bash /r/a/platforms/macos/gate-pool.sh --host auto --rev abcdef0123456789 -- --quick\n"
          "12 11 bash /tmp/gate-pool-snap.X/platforms/macos/gate-pool.sh --host auto --rev abcdef0123456789\n"
          "20 1 /Users/x/claude-code/claude --foo\n"
          "21 20 /bin/bash /r/b/platforms/macos/gate-pool.sh --host val --rev bbbbbb0123456789 --\n")
    runs = local_runs(ps)
    ok(sorted(runs) == ["11", "21"] and runs["11"]["repo"] == "/r/a", "the runs, not their copies or wrappers")
    ok(session_runs(ps) == ["bbbbbb012"], "and which one ends with its Claude session")
    many = {str(i): {"rev": f"{i:012x}", "host": "auto", "repo": "/r"} for i in range(50, 53)}
    s = {}
    ok(check_runs(many, s, 100) == {}, "runs that are going")
    ok(check_runs({}, json.loads(json.dumps(s)), 200, lambda r: True) == {}, "they finished with a result")
    ok("lost" in check_runs({}, json.loads(json.dumps(s)), 200, lambda r: False), "three vanished without one")
    ok(check_runs(dict(list(many.items())[1:]), json.loads(json.dumps(s)), 200, lambda r: False) == {}, "one alone was likely stopped")
    ok(check_runs({}, json.loads(json.dumps(dict(s, last=150))), 200, lambda r: None) == {}, "results it may not read: nothing said")
    ok("lost" in check_runs({}, json.loads(json.dumps(dict(s, last=200))), 9999, lambda r: None), "...unless this Mac was away")
    ok("lost" in check_runs({}, s, 200, lambda r: False) and check_runs(many, s, 300, lambda r: False) == {}, "started again: no longer lost")
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(d + "/build-gate-logs")
        r = {"repo": d, "rev": "abcdef012345", "host": "auto", "first": time.time() - 5}
        ok(not has_result(r), "no summary: no result")
        open(d + "/build-gate-logs/pool-abcdef012345-1-2.txt", "w").close()
        ok(has_result(r), "a new summary is a result")
        r["first"] = time.time() + 60
        ok(not has_result(r), "an older one isn't this run's")
        with open(d + "/set.conf", "w") as fh:
            fh.write("# WATCHER=no\nWATCHER=me@x  # mine\n")
        ok(setting(d + "/set.conf", "WATCHER") == "me@x" and setting(d + "/none", "WATCHER") == "", "the one setting; no file is off")
        with open(d + "/h.conf", "w") as fh:
            fh.write("# c\na local x\nb u@b y\n")
        ok([r[0] for r in read_conf(d + "/h.conf")] == ["a", "b"], "a conf's hosts")

    # Settling: two bad to open, two good to close, unknown changes nothing.
    s, p = {}, {"x:h": (True, "t", "b")}
    ok(settle(p, s)[0] == {}, "one bad check is not news")
    ok(settle({}, s)[0] == {} and settle(p, s)[0] == {}, "nor is a flapping one")
    o, new, _ = settle(p, s)
    ok("x:h" in o and new == ["x:h"], "two in a row are")
    ok(settle(p, s)[1] == [], "once")
    ok("x:h" in settle({}, s, lambda k: True)[0] and "x:h" in settle({}, s)[0], "it stays while unknown, and after one good check")
    ok(settle({}, s)[2] == ["x:h"] and not s["problems"], "two good ones close it")
    # An ask copied here from another lead Mac's state, about a Mac this one can't reach.
    ask = {"problems": {"memory:brm2": {"bad": 0, "open": True, "good": 1, "owner": True, "title": "restart brm2", "body": "b"}}}
    s, blind = json.loads(json.dumps(ask)), lambda k: True
    ok(all("memory:brm2" in settle({}, s, blind)[0] for _ in range(EXPIRE - 1)), "an ask outlives a Mac that is away for a while")
    ok(settle({}, s, blind) == ({}, [], ["memory:brm2"]) and not s["problems"], "but not for ever")
    s = json.loads(json.dumps(ask))
    for _ in range(EXPIRE - 1):
        settle({}, s, blind)
    settle({"memory:brm2": (True, "t", "b")}, s)
    ok("memory:brm2" in settle({}, s, blind)[0], "a new reading starts that count again")
    s = json.loads(json.dumps(ask))
    ok(settle({}, s, blind, out={"brm2"}) == ({}, [], ["memory:brm2"]), "a host that is out: its ask goes at once")
    ok(settle({"memory:brm2": (True, "t", "b")}, s, out={"brm2"}) == ({}, [], []) and not s["problems"], "and no new one comes")
    ok(settle(p, s, out={"brm2"}) is not None and "x:h" in settle(p, s, out={"brm2"})[0], "the others' still do")
    ok(not_asked({"maint": {"a"}, "travel": ["b", "c"], "hosts": {"a": {"ram": 1}, "b": None, "c": {"ram": 1}}}) == {"a", "b"},
       "out: in maint.txt, or travelling and out of reach")

    text = "## Waiting on you\n\n- **Publish:** x\n\n\n## Whenever you like\n\n- **Other:** y\n"
    item = [(True, "sign in", "do it")]
    up = update_waiting(text, item, "https://l")
    ok("- **Pool: sign in:** https://l -- do it\n- **Publish:** x" in up, "the bullet goes under Waiting on you")
    ok(update_waiting(up, item, "https://l") == up, "once, however often it runs")
    ok(update_waiting(up, [], "") == text, "and it leaves the file as it was")
    empty = "## Waiting on you\n\n## Whenever you like\n"
    ok(update_waiting(update_waiting(empty, item, ""), [], "").split() == empty.split(), "an empty list too")
    s = {}
    ok("quiet" in check_quiet(["QUIET nothing heard from 22:42 to 08:30"], s, 0), "the build host's note is passed on")
    ok("quiet" in check_quiet([], s, 3600) and check_quiet([], s, 13 * 3600) == {}, "for half a day")

    good = {"os": "Darwin", "sleep": 0, "ram": 100, "swap": 0, "free": 99, "battery": 0, "service": True, "runs": {}, "big": []}
    facts = {"now": 1e9, "hosts": {"a": good, "b": None}, "needed": ["a"], "maint": set(), "minutes": {}, "waiting": [],
             "travel": ["a"], "session": [], "network": {}, "aws": "stopped", "aws_gates": None, "gh": True, "beat": 1e9 - 60}
    red = lambda **k: [t for c, t in presleep(dict(facts, **k)) if c == "red"]
    ok(red() == [], "pre-sleep: all well, nothing red")
    ok(len(red(hosts={"a": dict(good, sleep=1, service=False, battery=1), "b": None}, session=["abc"], gh=False,
               aws="unknown the AWS login expired", beat=None)) == 5, "sleepy Mac, session run, both logins, no watchdog: five red")
    print("self-test " + ("FAILED" if bad else "passed"))
    return 1 if bad else 0


def pick_helper(hosts, dest, peers):
    """The first peer that answered and is not this Mac."""
    return next((n for n in peers if hosts.get(n) and dest.get(n) != "local"), None)


def maintenance():
    try:
        return {l.split("#")[0].strip() for l in open(TOOLS + "/maint.txt", encoding="utf-8")} - {""}
    except OSError:
        return set()


def age_of(path, now):
    try:
        return now - os.path.getmtime(path)
    except OSError:
        return None


def gather(a, now, seen):
    """Everything looked at, all at once: the facts presleep() and main() judge."""
    macs = read_conf(a.hosts, a.main_repo)
    linux = read_conf(a.linux_hosts, a.main_repo)
    spec = next(((r[0], r[1]) for r in linux if r[1].startswith("ec2:")), None)
    lin = [r for r in linux if not r[1].startswith("ec2:")]
    dest = {r[0]: r[1] for r in macs + lin}
    maint = maintenance()
    needed = [r[0] for r in macs if "bench" not in (r[5] if len(r) > 5 else "").split(",") and r[0] not in maint]
    needed += [r[0] for r in lin if (r[2] if len(r) > 2 else "gate") == "gate" and r[0] not in maint]
    f = {"now": now, "qt": {r[0]: r[2] for r in macs if len(r) > 2}, "dest": dest, "needed": needed, "maint": maint, "spec": spec, "travel": a.travel.split(","),
         "minutes": {r[0]: int(r[4]) for r in macs if len(r) > 4 and r[4].isdigit()}}
    with concurrent.futures.ThreadPoolExecutor(16) as pool:
        probes = {n: pool.submit(probe, d) for n, d in dest.items()}
        ips = {n: pool.submit(address, d) for n, d in dest.items() if d != "local"}
        state = pool.submit(sh, ["bash", LIB + "gate-ec2.sh", "state", spec[1]], None, 40) if spec else None
        gh = pool.submit(sh, ["gh", "auth", "status"], None, 20)
        f["hosts"] = {n: p.result() for n, p in probes.items()}
        ips = {n: p.result() for n, p in ips.items()}
        via = dict(zip(ips, pool.map(lambda ip: interface(ip) if ip else "", ips.values())))
        down = {n: ips[n] for n in ips if n in needed and not f["hosts"][n] and ips[n]}
        helper = pick_helper(f["hosts"], dest, a.peers.split(","))
        seen_by = set()
        if down and helper:
            cmd = "for i in " + " ".join(shlex.quote(i) for i in down.values()) + \
                  "; do nc -z -G 4 $i 22 >/dev/null 2>&1 && echo up=$i; done"
            seen_by = set(re.findall(r"up=(\S+)", sh(SSH + [dest[helper], cmd], timeout=40)[1]))
        f["network"] = check_network(down, via, helper, seen_by)
        line = state.result()[1].strip() if state else None
        f["aws"], f["aws_gates"] = line, None
        if line and line.startswith("running "):
            f["aws_gates"] = aws_gates(aws_ssh(spec[1], line))
        f["gh"] = gh.result()[0] == 0
    f["ps"] = sh(["ps", "-axo", "pid=,ppid=,command="])[1]
    f["session"] = session_runs(f["ps"])
    f["waiting"] = tickets([os.path.expanduser("~/gates-queue"), os.path.expanduser("~/gates/.linux-queue")], now)
    beat = age_of(a.heartbeat, now)
    f["beat"] = None if beat is None else now - beat
    return f


def main():
    ap = argparse.ArgumentParser(description="Say what is about to stall the gate pool.")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--once", action="store_true", help="one check (what it does anyway)")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--presleep", action="store_true")
    ap.add_argument("--hosts", default=LIB + "gate-hosts.conf")
    ap.add_argument("--linux-hosts", default=LIB + "gate-linux-hosts.conf")
    ap.add_argument("--main-repo", default="", help="a clone whose origin/main has the newest host lists")
    ap.add_argument("--own", default="")
    ap.add_argument("--travel", default="")
    ap.add_argument("--peers", default="")
    ap.add_argument("--link", default="", help="where the owner answers, put in each bullet")
    ap.add_argument("--watcher", default="", help="ssh destination that runs quiet-watch.sh")
    ap.add_argument("--waiting", default=TOOLS + "/waiting.md")
    ap.add_argument("--events", default=TOOLS + "/logs/hostwatch.events")
    ap.add_argument("--state", default=TOOLS + "/deck/poolwatch-seen.json")
    ap.add_argument("--settings", default=TOOLS + "/poolwatch.conf")
    ap.add_argument("--heartbeat", default=os.path.expanduser("~/gates/watchdog.heartbeat"))
    a = ap.parse_args()
    if a.self_test:
        return self_test()
    os.environ["PATH"] = "/opt/homebrew/bin:/usr/local/bin:" + os.environ.get("PATH", "/usr/bin:/bin") + ":/usr/sbin:/sbin"
    auto = set(re.split(r"[,\s]+", setting(a.settings, "UC_RESTART"))) - {""}
    may = set(re.split(r"[,\s]+", setting(a.settings, "NA_RESTART"))) - {""}
    a.link = a.link or setting(a.settings, "LINK")
    a.watcher = a.watcher or setting(a.settings, "WATCHER")
    a.own = a.own or setting(a.settings, "OWN") or OWN
    a.travel = a.travel or setting(a.settings, "TRAVEL") or TRAVEL
    a.peers = a.peers or setting(a.settings, "PEERS") or PEERS

    os.makedirs(os.path.dirname(a.heartbeat), exist_ok=True)
    lock = open(a.heartbeat + ".lock", "w")
    if not (a.dry_run or a.presleep):
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            print("another check is running")
            return 0
    now = time.time()
    try:
        seen = json.load(open(a.state, encoding="utf-8"))
    except (OSError, ValueError):
        seen = {}
    f = gather(a, now, seen)
    night = presleep(f)
    if a.presleep:
        mark = {"ok": "green ", "warn": "note  ", "red": "RED   "}
        for c, t in night:
            print(mark[c] + t)
        reds = sum(1 for c, _ in night if c == "red")
        print(f"\n{'Not ready: ' + str(reds) + ' red' if reds else 'Ready for the night'}")
        return 1 if reds else 0

    did = []                                    # what it fixed, for the log
    say = lambda t: did.append(t)
    found = check_macs(f["hosts"], set(a.own.split(",")))
    found.update(check_memory(f["hosts"], seen, now, auto))
    found.update(f["network"])
    if f["spec"]:
        found.update(check_aws(f["spec"][0], f["aws"], f["aws_gates"], seen, now))
    if not f["gh"]:
        found["github"] = (True, "sign in to GitHub again", "run `gh auth login` in Terminal on this Mac.")
    found.update(check_queue(f["waiting"]))
    try:
        audit = json.load(open(TOOLS + "/deck/audit-seen.json", encoding="utf-8")).get("_open", [])
        events = open(a.events, encoding="utf-8", errors="replace").read().splitlines()[-3000:]
    except (OSError, ValueError):
        audit, events = [], []
    ages = {"hostwatch": age_of(TOOLS + "/deck/hosts.json", now), "poolaudit": age_of(TOOLS + "/deck/audit-seen.json", now)}
    found.update(check_monitors(ages, audit, events, seen, now))
    found.update(check_runs(local_runs(f["ps"]), seen, now))
    found.update(check_quiet(heartbeat(a.watcher, a.dry_run) if a.watcher else [], seen, now))
    hour = time.localtime(now).tm_hour
    reds = [t for c, t in night if c == "red" and "watchdog" not in t]
    if reds and (hour >= 22 or hour < 5):
        found["presleep"] = (True, f"{len(reds)} thing(s) could spoil the night", "; ".join(t.strip() for t in reds) + ".")

    going = local_runs(f["ps"])
    due = {n: due_restart(n, m, may, f["maint"], going, seen, now) for n, m in f["hosts"].items() if m}

    if a.dry_run:
        for k, (owner, title, body) in found.items():
            print(f"{'owner ' if owner else 'claude'} {k}: {title}: {body}")
        up = [n for n, m in f["hosts"].items() if m]
        print(f"{len(found)} problem(s); answered: {', '.join(up)}; no answer: "
              f"{', '.join(n for n in f['hosts'] if n not in up) or 'none'}; AWS: {f['aws']}; "
              f"to force-stop Universal Control on: {', '.join(uc_due(f['hosts'], auto, seen, now)) or 'none'}; "
              f"to restart: {', '.join(n for n, d in due.items() if d[0]) or 'none'}")
        return 0

    # The five things it may fix.
    for n in uc_due(f["hosts"], auto, seen, now):
        why = restart_uc(f["dest"][n])
        seen["uc"][n] = {"at": now, "why": why}
        say(f"{n}: force-stopped Universal Control at {f['hosts'][n]['uc'] / 1024:.1f} GB, "
            + ("but " + why if why else "and it came back"))
        if not why:
            f["hosts"][n]["uc"] = 1
            found.pop("memory:" + n, None)
    found.update(check_uc(f["hosts"], seen))
    asks, said = check_restart(f["hosts"], f["dest"], f["qt"], seen, now)
    found.update(asks)
    did += said
    for n, (yes, why) in due.items():
        if yes:
            yes, why = restart_mac(n, f["dest"][n], f["hosts"][n], seen, now)
            say(f"{n}: " + (f"restarting it in a minute, {f['hosts'][n]['leak'] / 1024:.0f} GB lost" if yes else f"not restarted: {why}"))
        # While it takes care of it, or waits for a gate there to end, no ask.
        if yes or why in ("a gate holds it", "a run is waiting for it"):
            found.pop("memory:" + n, None)
    me = next((n for n, d in f["dest"].items() if d == "local"), None)
    if "sleep:" + str(me) in found and start_caffeinate():
        say(f"started {me}'s caffeinate service again")
        del found["sleep:" + me]
    for k in [k for k in found if k.startswith("dead:")]:
        if seen.get("problems", {}).get(k, {}).get("bad", 0) + 1 < CONFIRM:
            continue
        notes = clear_dead(f["dest"][k[5:]])
        if notes:
            say(f"{k[5:]}: " + "; ".join(notes))
            del found[k]
        else:
            found[k] = (True, found[k][1], found[k][2] + ". Ask Claude to clear it.")
    if "aws-idle" in found and stop_aws(f["spec"][1], f["aws"]):
        say(f"stopped {f['spec'][0]}: idle")
        del found["aws-idle"]
        seen.pop("aws_idle", None)

    dark = {n for n, m in f["hosts"].items() if not m}
    unsure = lambda k: k.split(":")[-1] in dark or (k.startswith("aws") and (f["aws"] or "").startswith("unknown") and "aws" not in found)
    open_, new, gone = settle(found, seen, unsure, out=not_asked(f))

    last, boot = seen.get("last"), 0
    m = re.search(r"sec = (\d+)", sh(["sysctl", "-n", "kern.boottime"])[1])
    boot = int(m.group(1)) if m else 0
    if last and now - last > 2.5 * EVERY_S:
        seen["gap"] = {"from": last, "to": now, "why": "restarted" if boot > last else "asleep or stopped"}
        say("no check from " + time.strftime("%H:%M", time.localtime(last)) + " until now: " + seen["gap"]["why"])
    seen["last"] = now

    try:
        waiting = open(a.waiting, encoding="utf-8").read()
    except OSError:
        waiting = ""
    waiting = update_waiting(waiting, [v for v in open_.values() if v[0]], a.link)
    write_if_changed(a.waiting, update_notes(waiting, restart_notes(seen, now)))
    stamp = time.strftime("%Y-%m-%d %H:%M ")
    lines = [f"WATCH {k} {open_[k][1]}: {open_[k][2]}" for k in new if k in open_]
    lines += [f"WATCH-OK {k}" for k in gone] + [f"WATCH-FIX {t}" for t in did]
    if lines:
        os.makedirs(os.path.dirname(a.events), exist_ok=True)
        with open(a.events, "a", encoding="utf-8") as fh:
            fh.writelines(stamp + l + "\n" for l in lines)
    write_if_changed(a.state, json.dumps(seen, indent=1))
    gap = seen.get("gap")
    if gap and now - gap["to"] > 12 * 3600:
        gap = None
    write_if_changed(a.heartbeat, json.dumps({"at": int(now), "every": EVERY_S, "asks": sum(1 for v in open_.values() if v[0]), "gap": gap}))
    print(stamp + f"{sum(1 for m in f['hosts'].values() if m)}/{len(f['hosts'])} hosts, {len(found)} seen, {len(open_)} open, "
          f"{int(time.time() - now)} s" + "".join("\n  " + l for l in lines))
    return 0


if __name__ == "__main__":
    sys.exit(main())
