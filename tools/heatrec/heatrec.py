#!/usr/bin/env python3
"""heatrec.py - does this Mac slow down from heat while qlcconsole runs a show?

Runs beside the app and changes nothing in it. Plain macOS tools, no sudo.
Works on any Apple silicon Mac with the system python3.

  heatrec.py record DIR [--app PATTERN] [--log APPLOG] [--every 10] [--for MIN]
      Write DIR/heat.csv, one row every 10 s, each flushed to disk at once, plus
      DIR/ticks.csv (every tick-log report, with the time it was seen) and
      DIR/late.csv (every late frame). Stop with Ctrl-C.
      PATTERN  picks the app's process (default: contents/macos/qlcconsole)
      APPLOG   the app's own output. Frame numbers need the app started like this:
                 QLC_TICKLOG=500 APP/Contents/MacOS/qlcconsole -d 0 ... > APPLOG 2>&1
               Without it everything else is still recorded.
      A phase name written to DIR/phase labels the rows that follow it.

  heatrec.py start DIR APP
      What "Record a show.command" uses: a recorder of its own, apart from the
      Terminal window. It times this Mac for a few seconds, waits for APP to open,
      records until it quits, and leaves DIR/verdict.txt. It keeps DIR/app.log
      under 50 MB by emptying it as it reads it.

  heatrec.py verdict DIR
      The run in a few plain sentences.

  heatrec.py summary DIR [--phase P] [--from MIN] [--to MIN]
      A table per phase and a verdict. --from/--to are minutes into the phase.

  heatrec.py compare DIR1[:PHASE] DIR2[:PHASE]
      Two runs side by side.

  heatrec.py cost       What one row costs this Mac.

Heat level: 0 normal, 1 moderate, 2 heavy, 3 trapping, 4 sleeping
(com.apple.system.thermalpressurelevel). NSProcessInfo.thermalState is recorded
beside it (0 nominal, 1 fair, 2 serious, 3 critical).
Fixed calculation: the same sum on one core at foreground priority, once a minute,
best of 3. calc_cpu_ms is the core's own time for it: it goes up when the clock
goes down. calc_wall_ms also counts waiting for a free core.
"""
import argparse, csv, ctypes, ctypes.util, os, re, signal, statistics, subprocess, sys, threading, time

HERE = os.path.abspath(__file__)
LOG_MAX = float(os.environ.get("HEATREC_LOG_MB", 50)) * 1e6
BUSY = 50  # whole-Mac CPU, %, over which a slow calculation says nothing about heat
COLS = ["time", "epoch", "phase", "heat_level", "thermal_state", "thermal_state_fresh",
        "power", "charge_pct", "low_power_mode", "idle_s", "app_pid", "app_cpu_pct", "app_rss_mb",
        "app_footprint_mb", "cpu_total_pct", "load1", "swap_mb", "calc_cpu_ms", "calc_wall_ms",
        "ticks", "tick_mean_ms", "tick_max_ms", "overruns", "late", "late_worst_ms", "busiest_others"]
LEVELS = {0: "normal", 1: "moderate", 2: "heavy", 3: "trapping", 4: "sleeping"}
CALC_N = 2500000

libc = ctypes.CDLL(ctypes.util.find_library("System"))
objc = ctypes.CDLL(ctypes.util.find_library("objc"))
ctypes.CDLL("/System/Library/Frameworks/Foundation.framework/Foundation")
objc.objc_getClass.restype = ctypes.c_void_p
objc.objc_getClass.argtypes = [ctypes.c_char_p]
objc.sel_registerName.restype = ctypes.c_void_p
objc.sel_registerName.argtypes = [ctypes.c_char_p]
_msg_id = ctypes.CFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p, ctypes.c_void_p)(("objc_msgSend", objc))
_msg_int = ctypes.CFUNCTYPE(ctypes.c_long, ctypes.c_void_p, ctypes.c_void_p)(("objc_msgSend", objc))


def sh(*cmd, timeout=10):
    try:
        return subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                              timeout=timeout).stdout.decode(errors="replace")
    except Exception:
        return ""


def thermal_state():
    info = _msg_id(objc.objc_getClass(b"NSProcessInfo"), objc.sel_registerName(b"processInfo"))
    return _msg_int(info, objc.sel_registerName(b"thermalState"))


def thermal_state_fresh():
    """The same reading from a new process, in case ours were ever stale."""
    return sh("osascript", "-l", "JavaScript", "-e",
              'ObjC.import("Foundation"); $.NSProcessInfo.processInfo.thermalState').strip()


def heat_level():
    m = re.search(r"(\d+)\s*$", sh("notifyutil", "-g", "com.apple.system.thermalpressurelevel"))
    return int(m.group(1)) if m else ""


def power():
    t = sh("pmset", "-g", "batt")
    src = "mains" if "AC Power" in t else "battery" if "Battery Power" in t else ""
    m = re.search(r"(\d+)%", t)
    return src, int(m.group(1)) if m else ""


def low_power():
    m = re.search(r"lowpowermode\s+(\d)", sh("pmset", "-g"))
    return int(m.group(1)) if m else ""


def idle_s():
    m = re.search(r'"HIDIdleTime"\s*=\s*(\d+)', sh("ioreg", "-c", "IOHIDSystem", "-d", "4", "-r"))
    return round(int(m.group(1)) / 1e9) if m else ""


def cpu_ticks():
    buf = (ctypes.c_uint32 * 4)()
    n = ctypes.c_uint32(4)
    libc.host_statistics(libc.mach_host_self(), 3, buf, ctypes.byref(n))
    return list(buf)  # user, system, idle, nice


def swap_mb():
    m = re.search(r"used = ([\d.]+)M", sh("sysctl", "-n", "vm.swapusage"))
    return round(float(m.group(1))) if m else ""


def secs(t):
    d, _, t = t.rpartition("-")
    s = 0.0
    for part in t.split(":"):
        s = s * 60 + float(part)
    return s + (int(d) * 86400 if d else 0)


def find_app(pattern):
    me = os.getpid()
    for line in sh("ps", "-Axo", "pid=,comm=").splitlines():
        pid, _, comm = line.strip().partition(" ")
        if pattern.lower() in comm.lower() and int(pid) != me:
            return int(pid)
    return None


def app_usage(pid):
    f = sh("ps", "-o", "time=,rss=", "-p", str(pid)).split()
    return (secs(f[0]), int(f[1]) / 1024) if len(f) == 2 else (None, None)


def footprint(pid):
    m = re.search(r"phys_footprint:\s*([\d.]+)\s*(KB|MB|GB)", sh("footprint", "-p", str(pid)))
    return round(float(m.group(1)) * {"KB": 1 / 1024, "MB": 1, "GB": 1024}[m.group(2)]) if m else ""


def busiest(app_pid):
    rows = []
    for line in sh("ps", "-Aceo", "pid=,pcpu=,comm=", "-r").splitlines()[:12]:
        pid, cpu, name = line.split(None, 2)
        if int(pid) not in (app_pid, os.getpid()) and float(cpu) >= 5:
            rows.append("%s %.0f%%" % (name[:24], float(cpu)))
    return "; ".join(rows[:4])


def calc_once():
    x = 1
    w, c = time.perf_counter(), time.thread_time()
    for _ in range(CALC_N):
        x = (x * 1103515245 + 12345) & 0x7FFFFFFF
    return (time.thread_time() - c) * 1000, (time.perf_counter() - w) * 1000


def calc():
    """Best of 3, on a thread at foreground (user-initiated) priority."""
    out = []

    def run():
        libc.pthread_set_qos_class_self_np(0x19, 0)
        out.extend(calc_once() for _ in range(3))
    t = threading.Thread(target=run)
    t.start()
    t.join()
    return round(min(a for a, _ in out), 2), round(min(b for _, b in out), 2)


class LogTail(threading.Thread):
    """Follows the app's log and stamps its tick reports and late frames."""
    TICK = re.compile(r"\[TICKLOG\] (\d+) ticks: mean ([\d.]+) ms, max ([\d.]+) ms, budget [\d.]+ ms, overruns (\d+)")
    OVER = re.compile(r"\[TICKLOG\] tick compute ([\d.]+) ms > budget")
    LATE = re.compile(r"MasterTimer is running late!.*?late_us:\s*(\d+).*?wall_us:\s*(\d+).*?cpu_us:\s*(\d+)")

    def __init__(self, path, outdir, phase, trim=False):
        super().__init__(daemon=True)
        self.path, self.phase, self.trim = path, phase, trim
        self.last = ("", "", "", "")
        self.late_n, self.late_worst = 0, 0
        self.ticks = Csv(os.path.join(outdir, "ticks.csv"), ["epoch", "phase", "ticks", "mean_ms", "max_ms", "overruns"])
        self.late = Csv(os.path.join(outdir, "late.csv"), ["epoch", "phase", "kind", "late_us", "wall_us", "cpu_us"])

    def run(self):
        f, rest = None, ""
        while True:
            if f is None:
                try:
                    f = open(self.path, errors="replace")
                except OSError:
                    time.sleep(1)
                    continue
            chunk = f.read(4_000_000)
            if chunk:
                lines = (rest + chunk).split("\n")
                rest = lines.pop()
                for ln in lines:
                    if "TICKLOG" in ln or "running late" in ln:
                        self.line(ln)
                continue
            if self.trim and os.fstat(f.fileno()).st_size > LOG_MAX:
                # Everything in it is read. The app appends, so it carries on at the top.
                os.truncate(self.path, 0)
                f.seek(0)
                rest = ""
            time.sleep(0.2)

    def line(self, ln):
        now, ph = "%.2f" % time.time(), self.phase()
        m = self.TICK.search(ln)
        if m:
            self.last = m.groups()
            self.ticks.row([now, ph] + list(self.last))
            return
        m = self.LATE.search(ln)
        if m:
            self.late_n += 1
            self.late_worst = max(self.late_worst, int(m.group(1)))
            self.late.row([now, ph, "late"] + list(m.groups()))
            return
        m = self.OVER.search(ln)
        if m:
            self.late.row([now, ph, "overrun", "", round(float(m.group(1)) * 1000), ""])


class Csv:
    def __init__(self, path, cols):
        new = not os.path.exists(path) or os.path.getsize(path) == 0
        self.f = open(path, "a", newline="")
        self.w = csv.writer(self.f)
        if new:
            self.row(cols)

    def row(self, r):
        self.w.writerow(r)
        self.f.flush()
        os.fsync(self.f.fileno())


class Recorder:
    def __init__(self, outdir, app, log, every, phase, trim=False):
        os.makedirs(outdir, exist_ok=True)
        self.app, self.every, self.phase = app, every, phase
        self.out = Csv(os.path.join(outdir, "heat.csv"), COLS)
        self.tail = LogTail(log, outdir, phase, trim) if log else None
        if self.tail:
            self.tail.start()
        calc()  # warm up
        self.n, self.ct, self.pid, self.pt, self.seen, self.late_seen = 0, cpu_ticks(), None, None, time.time(), 0

    def row(self, minute=None):
        if minute is None:
            minute = self.n % max(1, round(60 / self.every)) == 0
        r = dict.fromkeys(COLS, "")
        now = time.time()
        r["time"], r["epoch"] = time.strftime("%Y-%m-%d %H:%M:%S"), "%.1f" % now
        r["phase"], r["heat_level"], r["thermal_state"] = self.phase(), heat_level(), thermal_state()
        r["power"], r["charge_pct"] = power()
        r["idle_s"], r["swap_mb"], r["load1"] = idle_s(), swap_mb(), round(os.getloadavg()[0], 2)
        c2 = cpu_ticks()
        d = [(y - x) % 2**32 for x, y in zip(self.ct, c2)]
        self.ct = c2
        if self.n and sum(d):
            r["cpu_total_pct"] = round(100 * (1 - d[2] / sum(d)), 1)
        if self.pid is None or app_usage(self.pid)[0] is None:
            self.pid, self.pt = find_app(self.app), None
        if self.pid:
            t, rss = app_usage(self.pid)
            if t is not None:
                if self.pt is not None:
                    r["app_cpu_pct"] = round(100 * (t - self.pt) / (now - self.seen), 1)
                self.pt = t
                r["app_pid"], r["app_rss_mb"] = self.pid, round(rss)
                if minute:
                    r["app_footprint_mb"] = footprint(self.pid)
        self.seen = now
        r["busiest_others"] = busiest(self.pid)
        if self.tail:
            r["ticks"], r["tick_mean_ms"], r["tick_max_ms"], r["overruns"] = self.tail.last
            r["late"], self.late_seen = self.tail.late_n - self.late_seen, self.tail.late_n
            r["late_worst_ms"], self.tail.late_worst = round(self.tail.late_worst / 1000, 1), 0
        if minute:
            r["low_power_mode"], r["thermal_state_fresh"] = low_power(), thermal_state_fresh()
            r["calc_cpu_ms"], r["calc_wall_ms"] = calc()
        self.out.row([r[c] for c in COLS])
        self.n += 1

    def loop(self, going):
        """Rows every self.every seconds for as long as going() says, asked once a second."""
        nxt = time.time()
        while going():
            if time.time() >= nxt:
                self.row()
                nxt = max(nxt + self.every, time.time())
            time.sleep(max(0.05, min(1, nxt - time.time())))


def record(a):
    def phase():
        try:
            return open(os.path.join(a.dir, "phase")).read().strip()
        except OSError:
            return "run"
    signal.signal(signal.SIGTERM, lambda *_: sys.exit(0))
    end = time.time() + a.minutes * 60 if a.minutes else float("inf")
    Recorder(a.dir, a.app, a.log, a.every, phase).loop(lambda: time.time() < end)


def start(a):
    """Leave the Terminal's session, so closing its window reaches neither us nor the app."""
    os.makedirs(a.dir, exist_ok=True)
    out = open(os.path.join(a.dir, "recorder.txt"), "a")
    p = subprocess.Popen([sys.executable, HERE, "session", a.dir, a.app], stdin=subprocess.DEVNULL,
                         stdout=out, stderr=out, start_new_session=True, cwd="/")
    open(os.path.join(a.dir, "recorder.pid"), "w").write(str(p.pid))


def session(a):
    signal.signal(signal.SIGHUP, signal.SIG_IGN)
    now = ["before"]
    binary = os.path.join(a.app, "Contents/MacOS/")
    rec = Recorder(a.dir, binary, os.path.join(a.dir, "app.log"), 10, lambda: now[0], trim=True)
    for _ in range(5):  # what this Mac does before the app is open
        rec.row(minute=True)
        time.sleep(1)
    open(os.path.join(a.dir, "ready"), "w").close()
    t = time.time()
    while find_app(binary) is None:
        if time.time() > t + 120:
            print("The app did not open.")
            return
        time.sleep(0.5)
    now[0] = "show"
    rec.n = 0
    gone = []

    def going():
        if find_app(binary) is None:
            gone.append(1)
        else:
            gone.clear()
        return len(gone) < 2
    rec.loop(going)
    time.sleep(1)  # the log's last lines
    text = plain(a.dir)
    with open(os.path.join(a.dir, "verdict.new"), "w") as f:
        f.write(text + "\n")
    os.rename(os.path.join(a.dir, "verdict.new"), os.path.join(a.dir, "verdict.txt"))


# --- summary ---------------------------------------------------------------

def load(d, name):
    try:
        return list(csv.DictReader(open(os.path.join(d, name))))
    except OSError:
        return []


def num(rows, k):
    return [float(r[k]) for r in rows if r.get(k) not in ("", None)]


def analyse(d, phase, lo=None, hi=None):
    rows = [r for r in load(d, "heat.csv") if r["phase"] == phase]
    if not rows:
        return None
    t0 = float(rows[0]["epoch"])
    a0, a1 = t0 + (lo or 0) * 60, t0 + hi * 60 if hi else float("inf")
    cut = lambda rs: [r for r in rs if a0 <= float(r["epoch"]) < a1]
    rows = cut(rows)
    if not rows:
        return None
    s = {"phase": phase, "minutes": (float(rows[-1]["epoch"]) - float(rows[0]["epoch"])) / 60,
         "first": rows[0]["time"], "last": rows[-1]["time"], "levels": {}, "first_hot": None}
    for i, r in enumerate(rows):
        dt = float(rows[i + 1]["epoch"]) - float(r["epoch"]) if i + 1 < len(rows) else 0
        lv = max([int(r["heat_level"] or 0), int(r["thermal_state"] or 0)])
        s["levels"][lv] = s["levels"].get(lv, 0) + dt
        if lv and not s["first_hot"]:
            s["first_hot"] = (r["time"], (float(r["epoch"]) - t0) / 60, lv)
    s["disagree"] = sum(1 for r in rows if r["thermal_state_fresh"] not in ("", r["thermal_state"]))
    c, w = num(rows, "calc_cpu_ms"), num(rows, "calc_wall_ms")
    if c:
        k = max(1, min(5, len(c) // 3))
        m = (len(c) - k) // 2
        s["calc"] = (statistics.median(c[:k]), statistics.median(c[m:m + k]), statistics.median(c[-k:]), max(c))
        s["calc_median"], s["calc_wall_worst"] = statistics.median(c), max(w)
        s["calc_all"] = [(float(r["calc_cpu_ms"]), float(r["cpu_total_pct"] or 0) >= BUSY) for r in rows if r["calc_cpu_ms"]]
    for k in ("app_cpu_pct", "cpu_total_pct", "app_rss_mb", "app_footprint_mb", "swap_mb"):
        v = num(rows, k)
        s[k] = (statistics.mean(v), max(v)) if v else None
    s["battery_rows"] = sum(1 for r in rows if r["power"] == "battery")
    s["lpm"] = any(r["low_power_mode"] == "1" for r in rows)
    s["user_active"] = sum(1 for r in rows if r["idle_s"] not in ("",) and float(r["idle_s"]) < 10)
    tk = cut([r for r in load(d, "ticks.csv") if r["phase"] == phase])
    if len(tk) > 1:
        a, b = tk[0], tk[-1]
        n = int(b["ticks"]) - int(a["ticks"])
        span = float(b["epoch"]) - float(a["epoch"])
        s["ticks"], s["not_sent"] = n, max(0, round(span * 50) - n)
        s["overruns"] = int(b["overruns"]) - int(a["overruns"])
        s["tick_mean"] = (float(b["mean_ms"]) * int(b["ticks"]) - float(a["mean_ms"]) * int(a["ticks"])) / n
        lt = cut([r for r in load(d, "late.csv") if r["phase"] == phase])
        late = [r for r in lt if r["kind"] == "late"]
        s["late"] = len(late)
        s["late_worst"] = max([int(r["late_us"]) / 1000 for r in late], default=0)
        s["tick_max"], s["tick_max_since_start"] = None, float(b["max_ms"])
        if float(b["max_ms"]) > float(a["max_ms"]):
            s["tick_max"] = float(b["max_ms"])
    return s


def show(s, base=None):
    print("\n%s: %s to %s (%.0f min)" % (s["phase"], s["first"], s["last"][11:], s["minutes"]))
    p = lambda k, v: print("  %-26s %s" % (k, v))
    p("Heat level", ", ".join("%s %.1f min" % (LEVELS.get(k, k), v / 60) for k, v in sorted(s["levels"].items())))
    if s["first_hot"]:
        p("First above normal", "%s, %.1f min into the phase, %s" % (s["first_hot"][0], s["first_hot"][1], LEVELS.get(s["first_hot"][2])))
    if s["disagree"]:
        p("Heat readings disagree", "%d checks" % s["disagree"])
    if "calc" in s:
        p("Fixed calculation (ms)", "start %.1f, middle %.1f, end %.1f, worst %.1f" % s["calc"])
        if base:
            p("  against the baseline", "median %+.1f%%, worst %+.1f%%" % (100 * (s["calc_median"] / base - 1), 100 * (s["calc"][3] / base - 1)))
        p("  worst with waiting", "%.1f" % s["calc_wall_worst"])
    if "ticks" in s:
        n = s["ticks"]
        p("DMX frames", "%d; late %d (%.3f%%), worst %.1f ms late; over 20 ms of work %d; never sent %d" %
          (n, s["late"], 100 * s["late"] / n, s["late_worst"], s["overruns"], s["not_sent"]))
        p("Work per frame", "mean %.2f ms, max %s" % (s["tick_mean"], "%.2f ms" % s["tick_max"] if s["tick_max"] else
          "under %.2f ms (the maximum since the app started)" % s["tick_max_since_start"]))
    for k, name, u in (("app_cpu_pct", "App CPU (100% = 1 core)", "%"), ("app_rss_mb", "App memory, resident", " MB"),
                       ("app_footprint_mb", "App memory, footprint", " MB"), ("cpu_total_pct", "Whole Mac CPU", "%"), ("swap_mb", "Swap used", " MB")):
        if s[k]:
            p(name, "mean %.0f%s, max %.0f%s" % (s[k][0], u, s[k][1], u))
    if s["battery_rows"]:
        p("On battery", "%d rows" % s["battery_rows"])
    if s["lpm"]:
        p("Low Power Mode", "ON at some point")
    if s["user_active"]:
        p("Someone used the Mac", "%d rows" % s["user_active"])


def slower(s, base):
    """Whether two checks in a row took over 10% longer than the baseline: "quiet" if the
    Mac had room to spare in both, "busy" if only while other work filled it, else None."""
    if not base or "calc" not in s:
        return None
    pairs = [(a, b) for a, b in zip(s["calc_all"], s["calc_all"][1:]) if a[0] > base * 1.1 and b[0] > base * 1.1]
    if any(not a[1] and not b[1] for a, b in pairs):
        return "quiet"
    return "busy" if pairs else None


def verdict(s, base):
    bad = []
    hot = sum(v for k, v in s["levels"].items() if k) / 60
    if hot:
        bad.append("macOS reported heat pressure for %.1f min" % hot)
    slow = slower(s, base)
    if slow:
        bad.append("the core ran over 10% slower than the baseline for 2 checks or more in a row" +
                   (", while the whole Mac was busy" if slow == "busy" else ""))
    t = ("HEAT SEEN: " if hot else "NO HEAT REPORTED, but ") + "; ".join(bad) if bad else "NO HEAT SLOWDOWN SEEN"
    if "ticks" in s:
        t += ". DMX: " + ("%d of %d frames late, %d never sent" % (s["late"], s["ticks"], s["not_sent"]) if s["late"] or s["not_sent"] > 25
                          else "no late frames in %d" % s["ticks"])
    return t + "."


def plain(d):
    s = analyse(d, "show")
    if not s:
        return "Nothing was recorded while the app was open."
    base, out = baseline(d), []
    n = s["minutes"]
    out.append("Recorded %s to %s, %s with the app open." %
               (s["first"][:16], s["last"][11:16], "%.0f minutes" % n if n >= 1.5 else "about a minute" if n >= 0.75 else "under a minute"))
    hot = sum(v for k, v in s["levels"].items() if k) / 60
    slow = slower(s, base)
    if hot:
        top = LEVELS.get(max(s["levels"]), "high")
        out.append("HEAT: this Mac got hot. macOS first said so %.0f minutes in, for %.1f minutes in all; the worst level was %s." %
                   (s["first_hot"][1], hot, top))
        out.append("It ran slower than before the app was open." if slow else "It did not run noticeably slower.")
    elif slow == "quiet":
        out.append("HEAT: macOS reported none, but this Mac ran over 10% slower than before the app was open, "
                   "and it was not busy. That is worth looking into.")
    else:
        out.append("HEAT: no sign of it. macOS reported normal heat the whole time.")
        if n < 10:
            out.append("A run this short says little about heat: a Mac takes a while to warm up.")
        if slow:
            out.append("SPEED: this Mac ran over 10% slower at times, while other programs kept it busy.")
    if "ticks" not in s:
        out.append("LIGHTS: late frames could not be counted; there were too few timing reports from the app.")
    elif not s["late"]:
        out.append("LIGHTS: on time. None of %s frames were late." % format(s["ticks"], ","))
    else:
        out.append("LIGHTS: %s of %s frames were late, the worst by %.0f ms. %s" %
                   (format(s["late"], ","), format(s["ticks"], ","), s["late_worst"],
                    "That is worth looking into." if s["late"] > s["ticks"] / 1000 or s["late_worst"] > 100 else
                    "That is too few and too short to see on stage."))
    fp = num([r for r in load(d, "heat.csv") if r["phase"] == "show"], "app_footprint_mb")
    if len(fp) > 2:
        fp = fp[1:]  # the first is the app still opening
        out.append("MEMORY: the app went from %.0f MB to %.0f MB, %.0f MB at most." % (fp[0], fp[-1], max(fp)))
    if s["battery_rows"]:
        out.append("POWER: it ran on battery for part of this.")
    if s["lpm"]:
        out.append("POWER: Low Power Mode was on for part of this, which slows the Mac by itself.")
    return "\n".join(out)


def phases(d):
    return list(dict.fromkeys(r["phase"] for r in load(d, "heat.csv")))


def baseline(d):
    ps = phases(d)
    s = analyse(d, next((p for p in ps if p.startswith(("A", "before"))), ps[0]))
    return s.get("calc_median") if s else None


def summary(a):
    base = baseline(a.dir)
    for ph in [a.phase] if a.phase else phases(a.dir):
        s = analyse(a.dir, ph, a.lo, a.hi)
        if s:
            show(s, base)
            print("  VERDICT: " + verdict(s, base))


def compare(a):
    ss = []
    for spec in (a.one, a.two):
        d, _, ph = spec.partition(":")
        ph = ph or max(phases(d), key=lambda p: analyse(d, p)["minutes"])
        ss.append((spec, analyse(d, ph), baseline(d)))
    f = lambda s, k: s.get(k) if s.get(k) is not None else ""
    rows = [("", ss[0][0], ss[1][0]), ("phase",) + tuple(s["phase"] for _, s, _ in ss),
            ("minutes",) + tuple("%.0f" % s["minutes"] for _, s, _ in ss),
            ("minutes above normal heat",) + tuple("%.1f" % (sum(v for k, v in s["levels"].items() if k) / 60) for _, s, _ in ss),
            ("calculation median / worst ms",) + tuple("%.1f / %.1f" % (s["calc_median"], s["calc"][3]) if "calc" in s else "" for _, s, _ in ss),
            ("frames",) + tuple(str(f(s, "ticks")) for _, s, _ in ss),
            ("frames late",) + tuple(str(f(s, "late")) for _, s, _ in ss),
            ("work per frame, mean ms",) + tuple("%.2f" % s["tick_mean"] if "tick_mean" in s else "" for _, s, _ in ss),
            ("app CPU mean %",) + tuple("%.0f" % s["app_cpu_pct"][0] if s["app_cpu_pct"] else "" for _, s, _ in ss)]
    for r in rows:
        print("%-32s %-36s %s" % tuple(str(x) for x in r))
    for spec, s, b in ss:
        print("%s: %s" % (spec, verdict(s, b)))


def cost(_):
    def used():
        t = os.times()
        return t.user + t.system + t.children_user + t.children_system
    pid = os.getppid()
    c = used()
    for _ in range(20):
        heat_level(), thermal_state(), power(), idle_s(), swap_mb(), cpu_ticks(), app_usage(pid), busiest(pid)
    row = (used() - c) / 20
    c = used()
    calc(), thermal_state_fresh(), low_power(), footprint(pid)
    mn = used() - c
    print("a row %.0f ms of CPU, plus %.0f ms once a minute: %.2f%% of one core" %
          (row * 1000, mn * 1000, 100 * (row * 6 + mn) / 60))


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sp = ap.add_subparsers(dest="cmd", required=True)
    p = sp.add_parser("record")
    p.add_argument("dir")
    p.add_argument("--app", default="contents/macos/qlcconsole")
    p.add_argument("--log")
    p.add_argument("--every", type=float, default=10)
    p.add_argument("--for", dest="minutes", type=float)
    p.set_defaults(f=record)
    for name, f in (("start", start), ("session", session)):
        p = sp.add_parser(name)
        p.add_argument("dir")
        p.add_argument("app")
        p.set_defaults(f=f)
    p = sp.add_parser("verdict")
    p.add_argument("dir")
    p.set_defaults(f=lambda a: print(plain(a.dir)))
    p = sp.add_parser("summary")
    p.add_argument("dir")
    p.add_argument("--phase")
    p.add_argument("--from", dest="lo", type=float)
    p.add_argument("--to", dest="hi", type=float)
    p.set_defaults(f=summary)
    p = sp.add_parser("compare")
    p.add_argument("one")
    p.add_argument("two")
    p.set_defaults(f=compare)
    sp.add_parser("cost").set_defaults(f=cost)
    a = ap.parse_args()
    a.f(a)
