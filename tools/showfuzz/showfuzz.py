#!/usr/bin/env python3
"""Damaged files of every kind the engine reads, under a memory checker.

    showfuzz.py BUILD [--kinds show,qxf,...] [--seconds 60] [--jobs 4] [--work DIR]

BUILD is a clang build made with -DQLC_SHOWFUZZ=ON (README.md). Each kind
starts from the repo's own files (test shows and templates, fixture
definitions, effect scripts, profiles...), runs for the time given, and ends
with one line per different fault: what, where in our code, and the file that
does it. A file is run again with

    SHOWFUZZ=show SHOWFUZZ_LOUD=1 BUILD/tools/showfuzz/showfuzz FILE
"""

import argparse
import collections
import glob
import json
import os
import re
import shutil
import subprocess
import sys
import wave

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))

# kind: (globs of the files it starts from, most files, longest input)
KINDS = {
    "show": (["resources/templates/shows/*.qlcc", "test-workspaces/show-test.qxw", "test-workspaces/hazard-arming.qlcc",
              "test-workspaces/lantern-test.qxw", "test-workspaces/rainbow-movers.qlcc", "test-workspaces/SubCues-0.6.qlcc",
              "test-workspaces/PadBench.qlcc", "test-workspaces/staff-test.qxw", "test-workspaces/speed-spread-demo.qxw",
              "test-workspaces/help-demo.qxw", "test-workspaces/programtest.qxw"], 40, 120000),
    "import": (["test-workspaces/show-test.qxw", "test-workspaces/rainbow-movers.qlcc", "test-workspaces/SubCues-0.6.qlcc",
                "test-workspaces/PadBench.qlcc", "test-workspaces/speed-spread-demo.qxw"], 10, 120000),
    "qxf": (["resources/fixtures/*/*.qxf"], 120, 60000),
    "d4": (["engine/test/avolitesd4parser/*.d4", "engine/test/**/*.d4"], 20, 60000),
    "script": (["resources/effectscripts/*.js"], 250, 30000),
    "rgbscript": (["resources/rgbscripts/*.js"], 100, 30000),
    "profile": (["resources/inputprofiles/*.qxi"], 60, 60000),
    "modifier": (["resources/modifierstemplates/*.qxmt"], 20, 20000),
    "json": (["resources/bundles/*.json", "resources/effectpresets/*.json", "resources/inputprofiles/layouts/*.json",
              "resources/inputprofiles/pagesets/*.json"], 60, 60000),
    "resume": ([], 1, 4000),
    "desk": ([], 1, 8000),
    "eos": (["test-workspaces/eos-samples/*.asc", "engine/test/eosimporter/*.asc", "engine/test/**/*.asc"], 10, 250000),
    "sheet": (["engine/test/eosmagicsheetparser/*.xml", "engine/test/**/*sheet*.xml"], 10, 60000),
    "midi": (["engine/test/**/*.mid"], 10, 10000),
    "venue": (["engine/test/**/*.venue"], 10, 20000),
    "rig": (["resources/templates/shows/*.qlcc", "test-workspaces/staff-test.qxw"], 10, 120000),
    "corrections": (["test-workspaces/*.venues.xml"], 10, 20000),
    "image": (["resources/icons/*.gif", "resources/icons/png/*.png", "resources/icons/*.jpg"], 12, 60000),
    "wav": ([], 1, 40000),
    "mp3": (["engine/**/*.mp3"], 4, 40000),
}

ENV = {
    "ASAN_OPTIONS": "detect_leaks=0:new_delete_type_mismatch=0:detect_odr_violation=0:allocator_may_return_null=1:"
                    "handle_abort=1:max_allocation_size_mb=2000",
    "UBSAN_OPTIONS": "print_stacktrace=1",
    "QT_QPA_PLATFORM": "offscreen",
}


def seeds(kind, out):
    globs, most, longest = KINDS[kind]
    files = []
    for g in globs:
        files += sorted(glob.glob(os.path.join(REPO, g), recursive=True))
    files = [f for f in dict.fromkeys(files) if os.path.getsize(f) <= longest]
    step = max(1, len(files) // most)
    os.makedirs(out, exist_ok=True)
    for f in files[::step][:most]:
        shutil.copy(f, os.path.join(out, os.path.basename(f)))
    made(kind, out)
    return longest


def made(kind, out):
    """Files there is none of in the repo."""
    def put(name, text):
        with open(os.path.join(out, name), "wb") as f:
            f.write(text if isinstance(text, bytes) else text.encode())
    if kind == "wav":
        with wave.open(os.path.join(out, "a.wav"), "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(8000)
            w.writeframes(bytes(range(256)) * 40)
    elif kind == "mp3":
        # Silence: frames of 128 kbit/s at 44.1 kHz, with a name in front.
        put("a.mp3", b"ID3\x03\x00\x00\x00\x00\x00\x11TIT2\x00\x00\x00\x07\x00\x00\x00Silent" +
            (b"\xff\xfb\x90\x00" + bytes(413)) * 12)
    elif kind == "corrections":
        put("a.venues.xml", '<?xml version="1.0"?><VenueCorrections Version="1" Show="a.qlcc" Active="Hall"><Venue Name="Hall">'
            '<Fixture ID="0" Pan="1.5" Tilt="-2" X="0.1" Y="0.2" Z="0"/></Venue><Venue Name="Gym"/></VenueCorrections>')
    elif kind == "d4":
        put("a.d4", '<?xml version="1.0"?><Fixture Name="Spot 1" ShortName="Spot" Company="Made up"><Control>'
            '<Attribute ID="Dimmer" Name="Dimmer" Group="I"><Function Name="Dimmer" Dmx="0~65535"/></Attribute>'
            '<Attribute ID="Shutter" Name="Shutter" Group="I"><Function Name="Closed" Dmx="0~31"/><Function Name="Open" Dmx="255~32"/></Attribute>'
            '<Attribute ID="Pan" Name="Pan" Group="P"><Function Name="Pan" Dmx="0~65535"/></Attribute>'
            '<Attribute ID="Red" Name="Red" Group="C"><Function Name="Red" Dmx="0~255"/></Attribute></Control>'
            '<Mode Name="16 bit"><Include><Attribute ID="Dimmer" ChannelOffset="0,1"/><Attribute ID="Shutter" ChannelOffset="2"/>'
            '<Attribute ID="Pan" ChannelOffset="3,4"/><Attribute ID="Red" ChannelOffset="5"/></Include><Physical><Bulb Type="LED" '
            'Lumens="9000" ColourTemp="6500"/><Lens Name="PC" Degrees="10~40"/><Weight Kg="12.5"/><Size Height="0.5" Width="0.3" '
            'Depth="0.3"/><Focus Type="Head" PanMax="540" TiltMax="270"/></Physical></Mode><Palettes/></Fixture>')
    elif kind == "sheet":
        put("a.xml", '<?xml version="1.0"?><MAGICSHEET SHOWFILE_VERSION="115"><ETCGRAPHICSSCENE><ITEMLIST>'
            '<ITEM KEY="Triangle" ROT="0" POSX="-540" POSY="40"><ITEMDATA><RECT Y="0" W="40" X="0" H="20"/>'
            '<MAGICSHEET><TARGET TARGETLISTID="-1" TARGETID="51" TARGETTYPE="20"/><TEXT STR="51"/></MAGICSHEET></ITEMDATA></ITEM>'
            '<ITEM KEY="Triangle" POSX="-500" POSY="40"><ITEMDATA><MAGICSHEET><TARGET TARGETID="52" TARGETTYPE="20"/></MAGICSHEET></ITEMDATA></ITEM>'
            '<ITEM KEY="Button" POSX="0" POSY="0"><ITEMDATA><MAGICSHEET><TARGET TARGETLISTID="3" TARGETID="2" TARGETTYPE="6"/></MAGICSHEET></ITEMDATA></ITEM>'
            '</ITEMLIST></ETCGRAPHICSSCENE></MAGICSHEET>')
    elif kind == "eos":
        # The whole sample takes seconds each time: its first few records of each kind.
        for whole in glob.glob(os.path.join(out, "*.asc")):
            with open(whole, "rb") as f:
                records = re.split(rb"\r?\n(?=[^\s!])", f.read())
            os.remove(whole)
            seen = collections.Counter()
            few = []
            for r in records:
                word = r.split(None, 1)[0] if r.split() else b""
                seen[word] += 1
                if seen[word] <= 5 and len(r) < 2000:
                    few.append(r)
            put("few.asc", b"\n".join(few))
    elif kind == "venue":
        put("a.venue", '<?xml version="1.0"?><Venue Version="1"><PowerDistribution><Panel ID="1" Name="A">'
            '<Circuit ID="1" Name="1" Amps="20" Volts="120"/></Panel></PowerDistribution></Venue>')
    elif kind == "resume":
        put("resume.json", json.dumps({"version": 1, "show": "/a/Show.qlcc", "written": "2026-12-30T20:00:00Z",
                                       "lists": [{"chaser": 1, "list": 2, "cue": 3, "number": "1.0.1", "listName": "Main"}]}))
    elif kind == "desk":
        put("a.qdesk", '<?xml version="1.0"?><ThisComputersDesk Version="2"><Role Key="go" Identity="midi:x" Device="X" Plugin="MIDI" Channel="5" '
            'Control="GO" On="1"/><Role Key="gm" Identity="midi:x" Device="X" Plugin="MIDI" Channel="128" Control="Fader 9" On="0"/>'
            '<Job Key="next" Identity="midi:x" Device="X" Plugin="MIDI" Channel="7" Control="A"/></ThisComputersDesk>')
    elif kind == "json":
        put("headlayout.json", json.dumps({"key": "Make|Model|Mode", "cols": 3, "rows": 2, "cells": [[0, 0], [1, 0], [2, 1]]}))
        put("wled.json", json.dumps({"state": {"seg": [{"start": 0, "stop": 10, "rev": False}, {"start": 10, "stop": 20, "rev": True}]}}))
        put("index.json", json.dumps({"format": 1, "fixtures": [{"manufacturer": "A", "model": "B", "type": "Dimmer", "file": "A-B.qxf", "size": 900, "modes": [{"name": "1ch", "channels": 1}]}]}))
        put("opendeck.json", json.dumps({"opendeck": 1, "device": "x", "blocks": [{"block": 0, "section": 0, "values": [1, 2, 3]}]}))


def dictionary(kind, corpus, path):
    """The names, values and words the seeds use, for libFuzzer's own changes."""
    words = collections.Counter()
    for f in glob.glob(os.path.join(corpus, "*"))[:60]:
        with open(f, "rb") as h:
            text = h.read().decode("utf-8", "replace")
        if text.lstrip().startswith("<"):
            words.update(re.findall(r"</?([A-Za-z][A-Za-z0-9]{1,30})", text))
            words.update(m + '="' for m in re.findall(r' ([A-Za-z][A-Za-z0-9]{1,30})="', text))
        else:
            words.update(re.findall(r'"?[A-Za-z_][A-Za-z0-9_.]{2,24}"?', text))
    with open(path, "w") as h:
        for w, _ in words.most_common(600):
            if w.isascii():
                h.write('"%s"\n' % w.replace("\\", "\\\\").replace('"', '\\"'))


def where(log):
    """What went wrong and the first line of ours in its stack."""
    m = re.search(r"(?:ERROR: (?:AddressSanitizer|libFuzzer): ([^\n]{0,90}))", log)
    what = m.group(1) if m else "?"
    what = re.sub(r"0x[0-9a-f]+|\(.*|pc .*|on (unknown )?address.*", "", what).strip()
    frames = re.findall(r"#\d+ 0x[0-9a-f]+ in (.+?) (/[^\s:]+:\d+)", log[m.start():] if m else log)
    ours = [(f, p) for f, p in frames if REPO in p and "tools/showfuzz" not in p]
    if ours:
        name, place = ours[0]
        via = ours[1][1].replace(REPO + "/", "") if len(ours) > 1 else ""
        return "%s in %s (%s, from %s)" % (what, name.split("(")[0], place.replace(REPO + "/", ""), via)
    return what + " (nothing of ours in the stack)"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("build")
    p.add_argument("--kinds", default=",".join(KINDS))
    p.add_argument("--seconds", type=int, default=60)
    p.add_argument("--jobs", type=int, default=os.cpu_count())
    p.add_argument("--work", default="/tmp/showfuzz")
    a = p.parse_args()
    program = os.path.join(os.path.abspath(a.build), "tools/showfuzz/showfuzz")
    env = dict(os.environ, **ENV)
    env["SHOWFUZZ_AUDIO"] = os.path.join(os.path.abspath(a.build), "plugins/Audio")
    env["SHOWFUZZ_SHOW"] = os.path.join(REPO, "resources/templates/shows/Theatre-Stage.qlcc")
    faults = 0
    for kind in a.kinds.split(","):
        base = os.path.join(a.work, kind)
        corpus, bad = os.path.join(base, "corpus"), os.path.join(base, "faults")
        os.makedirs(bad, exist_ok=True)
        longest = seeds(kind, corpus)
        if not os.listdir(corpus):
            print("%-12s no file to start from" % kind)
            continue
        words = os.path.join(base, "words.dict")
        dictionary(kind, corpus, words)
        env["SHOWFUZZ"] = kind
        with open(os.path.join(base, "log.txt"), "wb") as log:
            subprocess.run([program, "-fork=%d" % a.jobs, "-ignore_crashes=1", "-ignore_timeouts=1", "-ignore_ooms=1",
                            "-timeout=20", "-rss_limit_mb=3000", "-max_total_time=%d" % a.seconds, "-max_len=%d" % longest,
                            "-dict=" + words, "-artifact_prefix=" + bad + "/", corpus],
                           env=env, stdout=log, stderr=subprocess.STDOUT, cwd=base)
        with open(os.path.join(base, "log.txt"), "rb") as h:
            text = h.read().decode("utf-8", "replace")
        runs = re.findall(r"#(\d+): cov: (\d+)", text)
        # Each file again by itself: one line for each different fault.
        seen = {}
        for f in sorted(glob.glob(bad + "/*"), key=os.path.getsize)[:80]:
            try:
                r = subprocess.run([program, "-timeout=20", "-rss_limit_mb=3000", f], env=env, stdout=subprocess.PIPE,
                                   stderr=subprocess.STDOUT, timeout=60)
                out = r.stdout.decode("utf-8", "replace")
                if r.returncode == 0:
                    out = "ERROR: libFuzzer: not again by itself"
            except subprocess.TimeoutExpired:
                out = "ERROR: libFuzzer: over a minute"
            seen.setdefault(where(out), []).append(f)
        print("%-12s %s runs, %s places reached, %d different faults" % (
            kind, runs[-1][0] if runs else "?", runs[-1][1] if runs else "?", len(seen)))
        for w, files in sorted(seen.items(), key=lambda x: -len(x[1])):
            print("  %3d x %s\n        %s" % (len(files), w, files[0]))
        for line in sorted(set(re.findall(r"(\S+:\d+:\d+: runtime error: [^\n]{0,140})", text)))[:40]:
            if REPO in line:
                print("  undefined: " + line.replace(REPO + "/", ""))
        sys.stdout.flush()
        faults += len(seen)
    return 1 if faults else 0


if __name__ == "__main__":
    sys.exit(main())
