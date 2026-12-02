#!/usr/bin/env python3
#
#  Q Light Controller Plus
#  check-shortcuts-docs.py
#
#  Licensed under the Apache License, Version 2.0 (the "License");
#  you may not use this file except in compliance with the License.
#  You may obtain a copy of the License at
#
#      http://www.apache.org/licenses/LICENSE-2.0.txt
#
#  Unless required by applicable law or agreed to in writing, software
#  distributed under the License is distributed on an "AS IS" BASIS,
#  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
#  See the License for the specific language governing permissions and
#  limitations under the License.
#
"""Fail on a lone Mac shortcut in the user guide (and warn in the course).

The app writes a shortcut once, as Qt's Ctrl, and Qt shows it as Cmd on a
Mac (Qt maps Ctrl -> Cmd, Meta -> Ctrl there), so Cmd+S in a doc is Ctrl+S
on Windows and Linux. The docs convention (docs/README.md,
"Shortcuts"): a page that uses the Mac glyphs says so once, near the top,
in a line containing both "⌘ is Ctrl" and (when it uses ⌥) "⌥ is Alt".
A line using ⌃ (the Mac Control key, which is the Windows key in Qt's
mapping and rarely what is meant) must spell out the Windows and Linux
keys on the same line ("Ctrl+F11 on Windows and Linux").

Scans docs/features/*.md (failing) and docs/course/**/*.md (listed in
tools/check-shortcuts-docs.course.txt: a page named there only warns; any
other course page fails, so the list only shrinks).

Usage: tools/check-shortcuts-docs.py [repo-root]     exit 1 on a finding
       tools/check-shortcuts-docs.py --self-test
"""
import os
import re
import sys

LEGEND_CMD = re.compile(r'⌘\s*(is|=|means)\s*\**\s*Ctrl', re.I)
LEGEND_OPT = re.compile(r'⌥\s*(is|=|means)\s*\**\s*Alt', re.I)
OWN_KEYS = re.compile(r'Ctrl\+|Windows|Linux|\bWin\b')


def check_text(text):
    """Return a list of (line number, message) for one page's text."""
    out = []
    lines = text.splitlines()
    body = [(i + 1, ln) for i, ln in enumerate(lines)]
    uses_cmd = any('⌘' in ln for _, ln in body)
    uses_opt = any('⌥' in ln for _, ln in body)
    head = "\n".join(lines[:40])
    if uses_cmd and not LEGEND_CMD.search(head):
        first = next(n for n, ln in body if '⌘' in ln)
        out.append((first, "uses ⌘ but has no '⌘ is Ctrl' legend in its first 40 lines"))
    if uses_opt and not LEGEND_OPT.search(head):
        first = next(n for n, ln in body if '⌥' in ln)
        out.append((first, "uses ⌥ but has no '⌥ is Alt' legend in its first 40 lines"))
    for n, ln in body:
        if '⌃' in ln and not OWN_KEYS.search(ln):
            out.append((n, "⌃ with no Windows/Linux key spelled out on the line"))
    return out


def self_test():
    ok = "# T\n\n⌘ is Ctrl and ⌥ is Alt on Windows and Linux.\n\n⌘S, ⌥⌘D\n"
    assert check_text(ok) == [], check_text(ok)
    assert check_text("# T\n\nPress ⌘S.\n"), "lone ⌘ not flagged"
    assert check_text("# T\n\n⌘ is Ctrl.\n\n⌥⌘D\n"), "lone ⌥ not flagged"
    assert check_text("# T\n\n⌘ is **Ctrl**.\n\n⌃⌘F full screen\n"), "bare ⌃ not flagged"
    assert not check_text("# T\n\n⌘ is **Ctrl**.\n\n⌃⌘F (Ctrl+F11 on Windows)\n")
    assert not check_text("# T\n\nNo shortcuts here, only ⇧-click.\n")
    print("check-shortcuts-docs: self-test ok")


def main():
    if "--self-test" in sys.argv[1:]:
        self_test()
        return 0
    args = [a for a in sys.argv[1:] if not a.startswith("-")]
    root = os.path.abspath(args[0] if args else os.path.join(os.path.dirname(__file__), ".."))
    base = os.path.join(root, "tools", "check-shortcuts-docs.course.txt")
    todo = set()
    if os.path.exists(base):
        with open(base, encoding="utf-8") as f:
            todo = {ln.strip() for ln in f if ln.strip() and not ln.startswith("#")}
    pages = []
    for d in ("docs/features", "docs/course"):
        for dp, _, fns in os.walk(os.path.join(root, d)):
            for fn in fns:
                if fn.endswith(".md"):
                    pages.append(os.path.relpath(os.path.join(dp, fn), root))
    fails = warns = stale = 0
    seen_todo = set()
    for rel in sorted(pages):
        with open(os.path.join(root, rel), encoding="utf-8") as f:
            found = check_text(f.read())
        if rel in todo:
            seen_todo.add(rel)
            if found:
                warns += 1
                continue
            print("%s: now clean; remove it from tools/check-shortcuts-docs.course.txt" % rel)
            stale += 1
            continue
        for n, msg in found:
            print("%s:%d: %s" % (rel, n, msg))
            fails += 1
    for rel in sorted(todo - seen_todo):
        print("tools/check-shortcuts-docs.course.txt names a page that is gone: %s" % rel)
        stale += 1
    print("check-shortcuts-docs: %d finding(s), %d course page(s) still on the list, %d stale"
          % (fails, warns, stale))
    return 1 if (fails or stale) else 0


if __name__ == "__main__":
    sys.exit(main())
