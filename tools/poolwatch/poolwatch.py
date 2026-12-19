#!/usr/bin/env python3
"""Say what is about to stall the gate pool, before it does.

On the night of 2026-12-18 the Mac that runs the pool slept for ten hours with
gates waiting on it, and an expired AWS login was found only when a run failed.
Each run of this script (every 5 min, on that Mac) looks for:

  sleep     one of the owner's pool Macs with no permanent caffeinate service,
            or any Mac that is running a gate and could fall asleep under it
  aws       the AWS login this Mac needs to start the on-demand Linux host
  aws-idle  that host running for 30+ min with no gate (it should stop itself)
  memory    a Mac with more than half its RAM in swap (the pool skips it)
  dead-run  a gate on a host whose process is gone but still holds the host, or
            a run that was started here and ended without leaving a result
  quiet     the build host saw this Mac go quiet (quiet-watch.sh, there)

What needs the owner becomes one bullet each under "Waiting on you" in the
Stream Deck's waiting.md ("- **Pool: ...", with --link); the bullet goes when
the problem does, and no other line of that file is touched. Everything new
also goes to the events file as "WATCH <key> <text>". Nothing is sent to anyone.

  tools/poolwatch/poolwatch.py              check, and update the two files
  tools/poolwatch/poolwatch.py --dry-run    check and print; write nothing
  tools/poolwatch/poolwatch.py --self-test  on made-up hosts and files
"""
import argparse
import concurrent.futures
import json
import os
import re
import subprocess
import sys
import tempfile
import time

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
TOOLS = os.path.expanduser("~/qlcconsole-tools")
OWN = "ender,newaudio,evoms"      # the owner's Macs that stay awake for good
SWAP_PART = 0.5                   # of RAM, the line gate-pool.sh draws too
AWS_IDLE_S = 30 * 60              # its own idle stop is 15 min
CONFIRM = 2                       # checks in a row before a dead run is news
LOST_KEEP_S = 2 * 3600            # how long a lost run stays on the list
PREFIX = "- **Pool: "

# Runs on each Mac. Prints key=value lines and changes nothing.
PROBE = r"""
echo "sleep=$(pmset -g | awk '$1=="sleep"{print $2; exit}')"
echo "held=$(pmset -g assertions | grep -cE 'caffeinate\).*(PreventUserIdleSystemSleep|PreventSystemSleep)')"
u=$(id -u); s=no
for d in gui user; do launchctl print $d/$u/org.qlcconsole.caffeinate 2>/dev/null | grep -q 'state = running' && s=yes; done
echo "service=$s"
echo "ram=$(( $(sysctl -n hw.memsize) / 1048576 ))"
echo "swap=$(sysctl -n vm.swapusage | sed -E 's/.*used = ([0-9]+).*/\1/')"
for f in "$HOME"/gates/*.running; do
    [ -e "$f" ] || continue
    i=${f##*/}; i=${i%.running}; p=$(cat "$HOME/gates/$i.pid" 2>/dev/null)
    if [ -z "$p" ]; then echo "run=$i starting"
    elif kill -0 "$p" 2>/dev/null; then echo "run=$i alive"; else echo "run=$i dead"; fi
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


def read_conf(path):
    """[(name, ssh destination)] from a gate-hosts.conf style file."""
    try:
        rows = [l.split() for l in open(path, encoding="utf-8")]
    except OSError:
        return []
    return [(r[0], r[1]) for r in rows if len(r) > 1 and not r[0].startswith("#")]


def parse_probe(text):
    out = {"runs": {}}
    for line in text.splitlines():
        k, eq, v = line.partition("=")
        if not eq:
            continue
        if k == "run":
            gate, _, state = v.partition(" ")
            out["runs"][gate] = state
        elif k in ("sleep", "held", "ram", "swap"):
            if v.strip().isdigit():
                out[k] = int(v)
        elif k == "service":
            out[k] = v.strip() == "yes"
    return out if "sleep" in out or "ram" in out else None


def probe(dest):
    if dest == "local":
        return parse_probe(sh(["bash", "-s"], PROBE)[1])
    ssh = ["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6", dest, "bash -s"]
    return parse_probe(sh(ssh, PROBE)[1])


def check_macs(macs, own, seen):
    """{key: (needs the owner, title, text)}. macs: {name: probe or None}."""
    found, dead = {}, {}
    for name, m in macs.items():
        if not m:
            continue                # hostwatch.py says when a host is down
        if name in own and m.get("service") is False:
            found["sleep-" + name] = (
                True, f"{name} can fall asleep",
                "its permanent caffeinate service isn't running. Ask Claude to start it again.")
        elif "alive" in m["runs"].values() and m.get("sleep") and not m.get("held"):
            found["sleep-" + name] = (
                True, f"{name} can fall asleep during a gate",
                f"it sleeps after {m['sleep']} idle minute(s) and nothing is keeping it awake.")
        ram, swap = m.get("ram", 0), m.get("swap", 0)
        if ram and swap > ram * SWAP_PART:
            found["memory-" + name] = (
                True, f"restart {name} when nothing is running",
                f"it is short on memory ({swap / 1024:.0f} GB of swap on {ram / 1024:.0f} GB of RAM), "
                "so no gate goes there.")
        for gate, state in m["runs"].items():
            if state != "dead":
                continue
            k = f"dead-{name}-{gate}"
            dead[k] = seen.get("dead", {}).get(k, 0) + 1
            if dead[k] >= CONFIRM:
                found[k] = (False, f"dead gate on {name}",
                            f"{gate} has no process but still holds {name}: clear it and run it again")
    seen["dead"] = dead
    return found


def aws_spec(path):
    return next(((n, d) for n, d in read_conf(path) if d.startswith("ec2:")), None)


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
    d = os.path.join(run["repo"], "build-gate-logs")
    try:
        names = os.listdir(d)
    except OSError:
        return False
    return any(n.startswith("pool-" + run["rev"]) and n.endswith(".txt")
               and os.path.getmtime(os.path.join(d, n)) >= run["first"] for n in names)


def check_runs(runs, seen, now, result=has_result):
    """A run seen here before, now gone, with no result written: it was lost."""
    known, lost = seen.get("runs", {}), seen.get("lost", {})
    for pid, r in known.items():
        same = runs.get(pid, {}).get("rev") == r["rev"]
        if not same and not result(r):
            lost[f"{r['rev']}-{pid}"] = {"host": r["host"], "at": now}
    back = {r["rev"] for r in runs.values()}
    lost = {k: v for k, v in lost.items() if now - v["at"] < LOST_KEEP_S and k.split("-")[0] not in back}
    seen["lost"] = lost
    seen["runs"] = {p: dict(r, first=known[p]["first"] if known.get(p, {}).get("rev") == r["rev"] else now)
                    for p, r in runs.items()}
    return {"lost-" + k: (False, "a gate was lost",
                          f"{k.split('-')[0]} (for {v['host']}) ended with no result: run it again unless it was "
                          "stopped on purpose") for k, v in lost.items()}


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

    mac = parse_probe("sleep=1\nheld=0\nservice=no\nram=36864\nswap=19831\nrun=a-1 alive\nrun=b-2 dead\nnoise\n")
    ok(mac["runs"] == {"a-1": "alive", "b-2": "dead"} and mac["swap"] == 19831, "the probe's lines are read")
    ok(parse_probe("Permission denied") is None, "a host that doesn't answer is not judged")
    seen = {}
    f = check_macs({"ender": mac}, {"ender"}, seen)
    ok("sleep-ender" in f and "memory-ender" in f, "no caffeinate service and half the RAM in swap: both said")
    ok(not any(k.startswith("dead-") for k in f), "a dead gate is not news on the first check")
    ok("dead-ender-b-2" in check_macs({"ender": mac}, {"ender"}, seen), "it is on the second")
    ok(check_macs({"ender": None}, {"ender"}, {}) == {}, "an unreachable Mac is left to hostwatch")
    lap = {"sleep": 1, "held": 0, "service": False, "runs": {}}
    ok(check_macs({"brm2": lap}, {"ender"}, {}) == {}, "a work laptop with no gate may sleep")
    ok("sleep-brm2" in check_macs({"brm2": dict(lap, runs={"a": "alive"})}, {"ender"}, {}), "not during a gate")
    ok(check_macs({"brm2": dict(lap, held=1, runs={"a": "alive"})}, {"ender"}, {}) == {}, "unless caffeinate holds it")

    ok("aws" in check_aws("aws", "unknown the AWS login expired: run 'aws login'", None, {}, 0), "expired login")
    s = {}
    ok(check_aws("aws", "running 1.2.3.4", 0, s, 1000) == {}, "AWS with no gate: not at once")
    ok("aws-idle" in check_aws("aws", "running 1.2.3.4", 0, s, 1000 + AWS_IDLE_S), "after 30 min")
    ok(check_aws("aws", "running 1.2.3.4", 1, s, 9999) == {} and "aws_idle" not in s, "a gate resets it")
    ok(check_aws("aws", "stopped", None, {}, 0) == {}, "stopped is fine")

    ps = ("10 1 caffeinate -ims bash /x/run.sh --rev abcdef012345\n"
          "11 10 /bin/bash /r/a/platforms/macos/gate-pool.sh --host auto --rev abcdef0123456789 -- --quick\n"
          "12 11 bash /tmp/gate-pool-snap.X/platforms/macos/gate-pool.sh --host auto --rev abcdef0123456789\n")
    runs = local_runs(ps)
    ok(list(runs) == ["11"] and runs["11"]["repo"] == "/r/a", "one run, not its copy or its wrapper")
    s = {}
    ok(check_runs(runs, s, 100) == {}, "a run that is going")
    ok(check_runs({}, dict(s), 200, lambda r: True) == {}, "it finished with a result")
    ok(len(check_runs({}, s, 200, lambda r: False)) == 1, "it vanished without one")
    ok(check_runs({"20": dict(runs["11"])}, s, 300, lambda r: False) == {}, "started again: no longer lost")
    with tempfile.TemporaryDirectory() as d:
        os.makedirs(d + "/build-gate-logs")
        run = {"repo": d, "rev": "abcdef012345", "host": "auto", "first": time.time() - 5}
        ok(not has_result(run), "no summary: no result")
        open(d + "/build-gate-logs/pool-abcdef012345-1-2.txt", "w").close()
        ok(has_result(run), "a new summary is a result")
        run["first"] = time.time() + 60
        ok(not has_result(run), "an older one isn't this run's")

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
    print("self-test " + ("FAILED" if bad else "passed"))
    return 1 if bad else 0


def main():
    ap = argparse.ArgumentParser(description="Say what is about to stall the gate pool.")
    ap.add_argument("--self-test", action="store_true")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--hosts", default=REPO + "/platforms/macos/gate-hosts.conf")
    ap.add_argument("--linux-hosts", default=REPO + "/platforms/macos/gate-linux-hosts.conf")
    ap.add_argument("--own", default=OWN)
    ap.add_argument("--link", default="", help="where the owner answers, put in each bullet")
    ap.add_argument("--watcher", default="", help="ssh destination that runs quiet-watch.sh")
    ap.add_argument("--waiting", default=TOOLS + "/waiting.md")
    ap.add_argument("--events", default=TOOLS + "/logs/hostwatch.events")
    ap.add_argument("--state", default=TOOLS + "/deck/poolwatch-seen.json")
    a = ap.parse_args()
    if a.self_test:
        return self_test()

    now = time.time()
    try:
        seen = json.load(open(a.state, encoding="utf-8"))
    except (OSError, ValueError):
        seen = {}
    macs = read_conf(a.hosts)
    spec = aws_spec(a.linux_hosts)
    with concurrent.futures.ThreadPoolExecutor(16) as pool:
        probes = {n: pool.submit(probe, d) for n, d in macs}
        beat = pool.submit(heartbeat, a.watcher, a.dry_run) if a.watcher else None
        state = pool.submit(sh, [REPO + "/platforms/macos/gate-ec2.sh", "state", spec[1]]) if spec else None
        ps = sh(["ps", "-axo", "pid=,ppid=,command="])[1]
        found = check_macs({n: p.result() for n, p in probes.items()}, set(a.own.split(",")), seen)
        if state:
            line, gates = state.result()[1].strip(), None
            if line.startswith("running "):
                dest = spec[1].split(":")[1] + "@" + line.split()[1]
                rc, out = sh(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=6", dest,
                              "ls -d ~/gates/.gatelock ~/gates/*.running 2>/dev/null | wc -l"])
                gates = int(out.split()[-1]) if rc == 0 and out.split() and out.split()[-1].isdigit() else None
            found.update(check_aws(spec[0], line, gates, seen, now))
        found.update(check_runs(local_runs(ps), seen, now))
        found.update(check_quiet(beat.result() if beat else [], seen, now))

    new = [k for k in found if k not in seen.get("open", [])]
    seen["open"] = list(found)
    if a.dry_run:
        for k, (owner, title, body) in found.items():
            print(f"{'owner ' if owner else 'claude'} {k}: {title}: {body}")
        print(f"{len(found)} problem(s); {sum(1 for p in probes.values() if p.result())} of {len(macs)} Macs answered")
        return 0
    try:
        text = open(a.waiting, encoding="utf-8").read()
    except OSError:
        text = ""
    write_if_changed(a.waiting, update_waiting(text, [v for v in found.values() if v[0]], a.link))
    if new:
        os.makedirs(os.path.dirname(a.events), exist_ok=True)
        with open(a.events, "a", encoding="utf-8") as f:
            for k in new:
                f.write(time.strftime("%Y-%m-%d %H:%M ") + f"WATCH {k} {found[k][1]}: {found[k][2]}\n")
    write_if_changed(a.state, json.dumps(seen, indent=1))
    return 0


if __name__ == "__main__":
    sys.exit(main())
