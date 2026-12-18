#!/usr/bin/env python3
"""hot.py SAMPLE [N]: main-thread self/inclusive time from a macOS `sample`
call graph (recursion counted once), plus a pruned tree of the app's frames."""
import re, sys, collections
path = sys.argv[1]; top = int(sys.argv[2]) if len(sys.argv) > 2 else 25
treepct = float(sys.argv[3]) if len(sys.argv) > 3 else 2.0
rx = re.compile(r'^([\s+!:|]*)(\d+)\s+(.*)$')
nodes = []; on = False
for l in open(path, errors='replace'):
    if l.startswith('Total number in stack'): break
    if re.match(r'^\s+\d+ Thread_', l):
        on = 'main-thread' in l
    if not on: continue
    m = rx.match(l.rstrip('\n'))
    if not m: continue
    t = m.group(3)
    lib = re.search(r'\(in ([^)]*)\)', t)
    s = re.sub(r'\s+\(in .*', '', t)
    nodes.append((len(m.group(1)), int(m.group(2)), s.strip(), lib.group(1) if lib else ''))
# build tree
root = [None, 0, 'root', '', []]; st = [(-1, root)]
for d, c, s, lib in nodes:
    while st[-1][0] >= d: st.pop()
    n = [d, c, s, lib, []]; st[-1][1][4].append(n); st.append((d, n))
def find(n):
    """the bench's 'sampled' lambda: what one op costs is under it"""
    if 'aRealShowsTreeCostsBench' in n[2] and 'operator()' in n[2]: return n
    for k in n[4]:
        r = find(k)
        if r: return r
base = find(root) or root[4][0]
tot = base[1]
selfc = collections.Counter(); incl = collections.Counter(); libs = collections.Counter(); lib = {}
def walk(n, seen):
    key = n[2]; lib[key] = n[3]
    sc = n[1] - sum(k[1] for k in n[4])
    if sc > 0: selfc[key] += sc; libs[n[3]] += sc
    new = key not in seen
    if new: incl[key] += n[1]
    s2 = seen | {key}
    for k in n[4]: walk(k, s2)
sys.setrecursionlimit(10000)
walk(base, frozenset())
pc = lambda c: '%5d %5.1f%%' % (c, 100.0 * c / tot)
short = lambda s: s if len(s) < 130 else s[:127] + '...'
print('==', path, 'samples under the loop:', tot)
print('-- self time by library:', ', '.join('%s %.0f%%' % (k, 100*v/tot) for k, v in libs.most_common(7)))
app = lambda s: lib[s] == 'showtreeview_test' or 'qlcplus' in lib[s]
print('-- total (inclusive), app functions'); 
for s, c in [x for x in incl.most_common() if app(x[0])][:top]: print(pc(c), ' self', pc(selfc[s]), ' ', short(s))
print('-- total (inclusive), Qt/system'); 
for s, c in [x for x in incl.most_common() if not app(x[0])][:12]: print(pc(c), ' self', pc(selfc[s]), ' ', short(s))
print('-- self, everything')
for s, c in selfc.most_common(top): print(pc(c), ' ', short(s), '[%s]' % lib[s])
print('-- tree of app frames >= %.1f%%' % treepct)
def tree(n, ind):
    show = lib[n[2]] and app(n[2])
    if n[1] < tot * treepct / 100: return
    if show: print('%s%5.1f%% %s' % ('  ' * ind, 100*n[1]/tot, short(n[2])))
    for k in sorted(n[4], key=lambda k: -k[1]): tree(k, ind + (1 if show else 0))
tree(base, 0)
