#!/usr/bin/env python3
"""Two computers saving one show in a synced folder: does a save, or unsaved
work, ever get lost without a word?

Runs the app twice, as two computers: each has its own folder, name, HOME and
settings, and a person (desk.cpp, loaded into the app) who adds cues, saves,
answers questions and quits. Offscreen, with no I/O plugins, so nothing is
sent and no board is opened. Opt-in, not in the gate; about 5 minutes.

    cmake -S . -B build -DQLC_TWODESKS=ON
    cmake --build build --target qlcconsole twodesks_desk
    tools/twodesks/twodesks.py --build build [--out DIR] [--sync syncthing]
                               [--show FILE.qlcc] [SITUATION...]

The folders are synced by copying, by Syncthing's rules (--sync copy, the
default): the later save is the show, the other one is put beside it as
Show.sync-conflict-<date>-<time>-<id>.qlcc. With --sync syncthing it is a real
Syncthing pair of its own, on this computer only, with nothing announced; the
program must be installed, and a person's own Syncthing is never touched.

The last line is "twodesks: N checks, M failed"; the status is 1 with one
failed. --out DIR keeps the folders, a picture of what each was told, and
log.txt.
"""

import argparse
import glob
import hashlib
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import sys
import tempfile
import time
import urllib.request
import xml.etree.ElementTree as ET

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MAC = sys.platform == "darwin"
SHOW = "TwoDesks.qlcc"
LAST_CUE = "1.0.8"      # new cues go after it (the course's finished show)
opt = None
results = []


def say(text):
    print(text, flush=True)
    with open(os.path.join(opt.out, "log.txt"), "a", encoding="utf-8") as f:
        f.write(text + "\n")


def check(what, ok, seen=""):
    results.append(bool(ok))
    say("  %s %s%s" % ("ok  " if ok else "FAIL", what, "" if ok or not seen else "\n       saw: %s" % seen))


class Desk:
    """One computer, and the app on it"""
    started = []

    def __init__(self, letter, name):
        self.letter, self.name = letter, name
        self.folder = os.path.join(opt.out, "folder", letter)
        self.dir = os.path.join(opt.out, "desk", letter)
        self.show = os.path.join(self.folder, SHOW)
        self.p = None
        for d in ("home", "noplugins"):
            os.makedirs(os.path.join(self.dir, d), exist_ok=True)

    def launch(self):
        for f in ("in", "out"):
            if os.path.exists(os.path.join(self.dir, f)):
                os.remove(os.path.join(self.dir, f))
        home = os.path.join(self.dir, "home")
        env = dict(os.environ, HOME=home, CFFIXED_USER_HOME=home, DESK_DIR=self.dir,
                   QLC_COMPUTER_NAME=self.name, QLCCONSOLE_NO_UPDATES="1", QT_QPA_PLATFORM="offscreen",
                   QLC_IOPLUGIN_DIR=os.path.join(self.dir, "noplugins"))
        env["DYLD_INSERT_LIBRARIES" if MAC else "LD_PRELOAD"] = opt.desk
        with open(os.path.join(self.dir, "app.log"), "ab") as log:
            self.p = subprocess.Popen([opt.app, "-o", self.show], env=env, cwd=self.dir, stdout=log, stderr=log)
        self.started.append(self.p)

    def start(self):
        """Opens the show; what is said then, or the question it asks first"""
        self.launch()
        return self.opened()

    def opened(self):
        end = time.time() + 180
        said = ""
        while time.time() < end:
            said = self.ask("state", 5) or ""
            if "Open the Saved Show" in said:
                return said
            if "StartupWindow" not in said and SHOW in said:
                time.sleep(1)       # what the load says comes after it
                return self.ask("state")
            if self.p.poll() is not None:
                break
            time.sleep(.3)
        raise SystemExit("%s did not open the show (%s): %s\nSee %s/app.log"
                         % (self.name, self.p.poll(), said, self.dir))

    def ask(self, line, wait=30):
        out = os.path.join(self.dir, "out")
        if os.path.exists(out):
            os.remove(out)
        with open(os.path.join(self.dir, "in.part"), "w", encoding="utf-8") as f:
            f.write(line)
        os.rename(os.path.join(self.dir, "in.part"), os.path.join(self.dir, "in"))
        end = time.time() + wait
        while time.time() < end and self.p.poll() is None:
            if os.path.exists(out):
                with open(out, encoding="utf-8") as f:
                    return f.read().strip()
            time.sleep(.05)
        return None

    def do(self, line):
        """Asked, and it must work"""
        said = self.ask(line)
        if said is None or said.startswith("ERROR"):
            check("%s: %s" % (self.name, line), False, said)
        return said or ""

    def cue(self, name):
        self.do("tab Show Tree")
        self.do("type cue " + LAST_CUE)
        time.sleep(.3)
        self.do('type cue + "%s"' % name)
        time.sleep(.4)
        said = self.do("state")
        if "nsaved changes" not in said:
            check("%s: new cue %s" % (self.name, name), False, said)

    def save(self):
        """File > Save; what is said then, or the question it asks"""
        self.do("menu File/Save")
        time.sleep(1)
        said = self.do("state")
        if "no definition on this computer" in said:    # no fixture library in a build folder
            self.do("press Save")
            time.sleep(1)
            said = self.do("state")
        return said

    def signal(self, signo):
        self.p.send_signal(signo)
        time.sleep(1.5)
        for base, _, files in os.walk(os.path.join(self.dir, "home")):
            if "last-signal.txt" in files:
                with open(os.path.join(base, "last-signal.txt"), encoding="utf-8") as f:
                    return f.read().strip()
        return ""

    def quit(self):
        """Saves and quits, as `pkill -USR2` does"""
        said = self.signal(signal.SIGUSR2)
        try:
            self.p.wait(20)
        except subprocess.TimeoutExpired:
            check("%s quits" % self.name, False, said)
            self.crash()
        return said

    def crash(self):
        self.p.kill()
        self.p.wait()

    def picture(self, name):
        self.ask("size 1440x900")
        time.sleep(.3)
        self.ask("shot " + os.path.join(opt.out, "%s-%s.png" % (name, self.letter)))

    def earlier(self):
        return (self.ask("list File/Earlier Saves") or "").replace("\n", " | ")


def cues(path):
    """The cues of this test (A1, B2...) in that show"""
    try:
        with open(path, encoding="utf-8", errors="replace") as f:
            return " ".join(sorted(set(re.findall(r'Name="([AB]\d+)"', f.read())))) or "none"
    except OSError:
        return "missing"


def files(folder):
    found = {}
    for base, dirs, names in os.walk(folder):
        dirs[:] = [d for d in dirs if not d.startswith(".st")]
        for name in names:
            path = os.path.join(base, name)
            if not name.startswith(".syncthing."):      # half of one it was fetching
                with open(path, "rb") as f:
                    found[os.path.relpath(path, folder)] = hashlib.sha256(f.read()).hexdigest()
    return found


class Copying:
    """Syncthing's rules, by copying: what changed on one side goes to the
    other; changed on both, the later one stays and the other is put beside it"""

    def __init__(self):
        self.last = {}

    def on(self):
        self.last = {}
        self.settle()

    def off(self):
        pass

    @staticmethod
    def put(src, dst):
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        part = os.path.join(os.path.dirname(dst), ".syncthing.%s.tmp" % os.path.basename(dst))
        shutil.copy2(src, part)
        os.replace(part, dst)

    def settle(self):
        a, b = (os.path.join(opt.out, "folder", x) for x in "AB")
        fa, fb = files(a), files(b)
        for name in sorted(set(fa) | set(fb) | set(self.last)):
            pa, pb, was = os.path.join(a, name), os.path.join(b, name), self.last.get(name)
            if fa.get(name) == fb.get(name):
                continue
            if fa.get(name) == was:
                self.put(pb, pa) if name in fb else os.remove(pa)
            elif fb.get(name) == was:
                self.put(pa, pb) if name in fa else os.remove(pb)
            elif name not in fa or name not in fb:      # deleted here, changed there: the change stays
                self.put(pa, pb) if name in fa else self.put(pb, pa)
            else:
                later, other = (pa, pb) if os.path.getmtime(pa) >= os.path.getmtime(pb) else (pb, pa)
                stem, ending = os.path.splitext(name)
                beside = stem + time.strftime(".sync-conflict-%Y%m%d-%H%M%S-TWODESK") + ending
                for folder in (a, b):
                    self.put(other, os.path.join(folder, beside))
                self.put(later, other)
        self.last = files(a)


class Syncthing:
    """A real pair, on this computer only"""

    def __init__(self):
        self.running = {}
        free = [socket.socket() for _ in range(4)]      # held together, so all four differ
        for one in free:
            one.bind(("127.0.0.1", 0))
        ports = [one.getsockname()[1] for one in free]
        self.api, self.port = dict(zip("AB", ports[:2])), dict(zip("AB", ports[2:]))
        for one in free:
            one.close()
        ids = {}
        for x in "AB":
            subprocess.run(["syncthing", "generate", "--home=" + self.home(x), "--no-default-folder"],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            ids[x] = subprocess.run(["syncthing", "--home=" + self.home(x), "--device-id"], check=True,
                                    capture_output=True, text=True).stdout.strip()
        for x in "AB":
            self.configure(x, ids)

    @staticmethod
    def home(x):
        return os.path.join(opt.out, "syncthing", x)

    def configure(self, x, ids):
        path = os.path.join(self.home(x), "config.xml")
        tree = ET.parse(path)
        root = tree.getroot()
        for e in root.findall("folder") + root.findall("device"):
            root.remove(e)
        folder = ET.SubElement(root, "folder", id="shows", label="shows", type="sendreceive",
                               path=os.path.join(opt.out, "folder", x), rescanIntervalS="3600")
        # Its own default, but only where it writes the folder itself: left out, or 0,
        # it is none, and the save that loses is gone.
        ET.SubElement(folder, "maxConflicts").text = "10"
        for name, i in ids.items():
            ET.SubElement(folder, "device", id=i)
            device = ET.SubElement(root, "device", id=i, name=name)
            ET.SubElement(device, "address").text = "tcp://127.0.0.1:%d" % self.port[name]
        root.find("gui/address").text = "127.0.0.1:%d" % self.api[x]
        root.find("gui/apikey").text = "twodesks"
        options = root.find("options")
        for key, value in {"listenAddress": "tcp://127.0.0.1:%d" % self.port[x],
                           "globalAnnounceEnabled": "false", "localAnnounceEnabled": "false",
                           "relaysEnabled": "false", "natEnabled": "false", "crashReportingEnabled": "false",
                           "urAccepted": "-1", "autoUpgradeIntervalH": "0", "startBrowser": "false",
                           "reconnectionIntervalS": "5"}.items():
            for e in options.findall(key):
                options.remove(e)
            ET.SubElement(options, key).text = value
        tree.write(path)

    def on(self):
        for x in "AB":
            os.makedirs(os.path.join(opt.out, "folder", x, ".stfolder"), exist_ok=True)
            if x not in self.running:
                for index in glob.glob(os.path.join(self.home(x), "index*")) if self.fresh else []:
                    shutil.rmtree(index)
                with open(os.path.join(self.home(x), "run.log"), "ab") as log:
                    self.running[x] = subprocess.Popen(
                        ["syncthing", "--home=" + self.home(x), "--no-browser", "--no-restart"],
                        stdout=log, stderr=log, env=dict(os.environ, HOME=self.home(x)))
        self.fresh = False
        self.settle()

    fresh = True

    def off(self):
        for p in self.running.values():
            p.terminate()
        for p in self.running.values():
            p.wait()
        self.running = {}

    def ask(self, x, path, method="GET"):
        request = urllib.request.Request("http://127.0.0.1:%d/rest/%s" % (self.api[x], path), method=method,
                                         headers={"X-API-Key": "twodesks"})
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        return json.loads(opener.open(request, timeout=20).read() or b"null")

    def settle(self):
        """Both idle, with nothing to fetch, three looks in a row"""
        calm, end = 0, time.time() + 120
        while time.time() < end and calm < 3:
            try:
                calm += 1
                for x in "AB":
                    self.ask(x, "db/scan?folder=shows", "POST")
                for x in "AB":
                    status = self.ask(x, "db/status?folder=shows")
                    links = self.ask(x, "system/connections")["connections"].values()
                    if status["state"] != "idle" or status["needTotalItems"] or not any(c["connected"] for c in links):
                        calm = 0
            except (OSError, ValueError, KeyError):
                calm = 0
            time.sleep(1)
        if calm < 3:
            check("the sync settles", False)


def start_over(sync):
    sync.off()
    for d in ("folder", "desk"):
        shutil.rmtree(os.path.join(opt.out, d), ignore_errors=True)
    for x in "AB":
        os.makedirs(os.path.join(opt.out, "folder", x))
    a, b = Desk("A", "Desk-One"), Desk("B", "Desk-Two")
    shutil.copy(opt.show, a.show)
    os.utime(a.show, (time.time() - 3600,) * 2)
    sync.fresh = True
    sync.on()
    return a, b


def after(sync, a, b, what, want):
    """Synced: both folders the same, the show and what is beside it as in
    @want ({name's beginning: its cues}), and nothing else"""
    sync.settle()
    fa, fb = files(a.folder), files(b.folder)
    check("%s: both folders are the same" % what, fa == fb, sorted(set(fa.items()) ^ set(fb.items())))
    there = {n: cues(os.path.join(a.folder, n)) for n in fa if not n.startswith("Earlier Saves")}
    left = dict(there)
    for start, contents in want.items():
        name = start if start in left else next((n for n in left if n != SHOW and n.startswith(start)), None)
        check("%s: %s has %s" % (what, start, contents), name and left.pop(name) == contents, there)
    check("%s: nothing else beside the show" % what, not left, left)
    return [cues(os.path.join(a.folder, n)) for n in sorted(fa) if n.startswith("Earlier Saves")]


CONFLICT = "TwoDesks.sync-conflict-"
TOLD = "Two computers saved " + SHOW
CHANGED = "Another computer changed " + SHOW


def turns(sync):
    """In turn: one saves and quits, the other opens it and saves, and back"""
    a, b = start_over(sync)
    a.start(), a.cue("A1"), a.quit()
    after(sync, a, b, "A saved", {SHOW: "A1"})
    b.start(), b.cue("B1"), b.quit()
    after(sync, a, b, "B saved", {SHOW: "A1 B1"})
    a.start(), a.cue("A2"), a.save(), a.cue("A3"), a.save(), a.quit()
    kept = after(sync, a, b, "A saved twice", {SHOW: "A1 A2 A3 B1"})
    check("every save before it is kept", kept == ["none", "A1", "A1 B1", "A1 A2 B1"], kept)
    said = b.start()
    check("nothing is said of another version", TOLD not in said, said)
    listed = b.earlier()
    check("B lists them all, A's too", listed.count("Cues") == 5 and "Other Version" not in listed, listed)
    b.quit()


def behind(sync):
    """Both have it open; one saves, then the other, still on the older show"""
    a, b = start_over(sync)
    a.start(), b.start(), b.cue("B1"), a.cue("A1"), a.save()
    after(sync, a, b, "A saved", {SHOW: "A1"})
    time.sleep(35)
    said = b.do("state")
    check("B is told within half a minute", CHANGED in said, said)
    said = b.save()
    check("Save asks", "Replace" in said and "changed by another computer" in said, said)
    b.picture("behind")
    b.do("press Replace")
    time.sleep(2)
    after(sync, a, b, "B replaced it", {SHOW: "B1", "TwoDesks (other copy ": "A1"})
    a.quit(), b.quit()


def together(sync):
    """Both save before either has the other's, and stay open"""
    a, b = start_over(sync)
    a.start(), b.start(), a.cue("A1"), b.cue("B1")
    a.save(), b.save()
    after(sync, a, b, "synced", {SHOW: "B1", CONFLICT: "A1"})
    time.sleep(35)
    said = a.do("state")
    check("A, whose save lost, is told within half a minute", CHANGED in said, said)
    said = b.do("state")
    check("B, whose save is the show, is told too", TOLD in said, said)
    b.picture("together")
    a.crash(), b.crash()


def closed(sync):
    """The same, and both quit: told when the show is opened again"""
    a, b = start_over(sync)
    a.start(), b.start(), a.cue("A1"), b.cue("B1")
    a.quit(), b.quit()
    after(sync, a, b, "synced", {SHOW: "B1", CONFLICT: "A1"})
    said = a.start()
    check("A is told", TOLD in said, said)
    check("it is in A's list", "Other Version: " in a.earlier(), a.earlier())
    a.picture("closed")
    a.do("menu Earlier Saves/Other Version")
    time.sleep(8)
    said = a.do("state")
    check("A opens it as the show", "This is the save from" in said, said)
    a.save(), a.quit()
    kept = after(sync, a, b, "A made it the show", {SHOW: "A1", CONFLICT: "A1"})
    check("B's save is an earlier one", kept == ["none", "B1"], kept)
    said = b.start()
    check("nothing is missing now: B isn't told", TOLD not in said and "Other Version" not in b.earlier(), said)
    b.quit()


def apart(sync):
    """Both work for a while with no connection, then the sync catches up"""
    a, b = start_over(sync)
    sync.off()
    a.start(), b.start()
    for i in range(1, 8):
        a.cue("A%d" % i), a.save(), b.cue("B%d" % i), b.save()
    a.quit(), b.quit()
    sync.on() if isinstance(sync, Syncthing) else None
    each = ["A1 A2 A3 A4 A5 A6 A7", "B1 B2 B3 B4 B5 B6 B7"]
    kept = after(sync, a, b, "back together", {SHOW: each[1], CONFLICT: each[0]})
    check("both computers' earlier saves are kept", len(kept) == 13, kept)
    for desk in (a, b):
        said = desk.start()
        check("%s is told" % desk.name, TOLD in said, said)
        desk.quit()


def crash(sync):
    """Both have unsaved work when they stop dead"""
    a, b = start_over(sync)
    a.start(), b.start(), a.cue("A1"), b.cue("B1")
    a.do("slot slotAutosave"), b.do("slot slotAutosave")
    time.sleep(2)
    a.crash(), b.crash()
    after(sync, a, b, "stopped", {SHOW: "none", SHOW + ".Desk-One": "A1", SHOW + ".Desk-Two": "B1"})
    said = a.start()
    check("A is asked about its own copy", "Recover" in said and "Desk-Two" not in said, said)
    a.picture("crash")
    a.do("press Recover")
    time.sleep(1)
    a.opened(), a.do("tab Show Tree"), a.save(), a.quit()
    after(sync, a, b, "A recovered it and saved", {SHOW: "A1", SHOW + ".Desk-Two": "B1"})
    said = b.start()
    check("B is still asked about its own", "Recover" in said, said)
    b.crash()


SITUATIONS = [turns, behind, together, closed, apart, crash]


def main():
    global opt
    names = [f.__name__ for f in SITUATIONS]
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--build", default=os.path.join(REPO, "build"))
    p.add_argument("--app", help="the app (default: the build's)")
    p.add_argument("--show", default=os.path.join(REPO, "docs/course/shows/lesson-3-9-finish.qlcc"))
    p.add_argument("--sync", choices=["copy", "syncthing"], default="copy")
    p.add_argument("--out", help="a new or empty folder to keep")
    p.add_argument("situation", nargs="*", metavar="SITUATION", help=", ".join(names))
    opt = p.parse_args()
    if set(opt.situation) - set(names):
        p.error("no such situation; there are %s" % ", ".join(names))
    opt.app = os.path.abspath(opt.app or os.path.join(opt.build, "main", "qlcconsole"))
    found = [f for f in glob.glob(os.path.join(os.path.abspath(opt.build), "tools", "twodesks", "libtwodesks_desk.*"))
             if f.endswith(".dylib" if MAC else ".so")]
    if not found or not os.path.exists(opt.app):
        p.error("build qlcconsole and twodesks_desk with -DQLC_TWODESKS=ON first")
    opt.desk = found[0]
    if opt.out and os.path.isdir(opt.out) and os.listdir(opt.out):
        p.error("%s is not empty" % opt.out)        # its folders are emptied: never a person's
    opt.out = os.path.realpath(opt.out or tempfile.mkdtemp(prefix="twodesks-"))
    os.makedirs(opt.out, exist_ok=True)
    if hasattr(os, "geteuid") and os.geteuid() == 0:
        p.error("not as root: the app would write to the system's folders")

    sync = Syncthing() if opt.sync == "syncthing" else Copying()
    say("twodesks: %s, sync: %s, in %s" % (opt.app, opt.sync, opt.out))
    try:
        for f in SITUATIONS:
            if not opt.situation or f.__name__ in opt.situation:
                say("\n%s: %s" % (f.__name__, " ".join(f.__doc__.split())))
                f(sync)
    finally:
        sync.off()
        for p in Desk.started:
            if p.poll() is None:
                p.kill()
    say("\ntwodesks: %d checks, %d failed" % (len(results), results.count(False)))
    return 1 if False in results else 0


if __name__ == "__main__":
    sys.exit(main())
