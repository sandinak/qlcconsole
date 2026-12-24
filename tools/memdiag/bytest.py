import gzip,re,sys,statistics as st
from datetime import datetime as D
S=sys.argv[1]
ser=[l.split("#")[0].strip() for l in open(S+"/unittest-serial.txt")]; ser=[x for x in ser if x]
rowsall=[]
for n in ("val","ender","newaudio"):
    R=[]
    for l in gzip.open(f"{S}/mw/{n}.gz","rt"):
        p=l.rstrip("\n").split("|"); m=re.search(r"anon\s+(\d+) MB\s+compressed\s+(\d+) MB\s+swap\s+(\d+) MB\s+procs\s+(\d+)",p[2])
        if m and p[0].strip(): a,c,s,o=map(int,m.groups()); R.append((D.strptime(p[0],"%Y-%m-%d %H:%M:%S").timestamp(),a+c-o))
    def at(t,w=120):
        v=[y for x,y in R if abs(x-t)<=w]; return st.median(v) if v else None
    runs=[];cur=None
    for l in gzip.open(f"{S}/gl/{n}2.gz","rt",errors="replace"):
        m=re.match(r"@@ \./\w+-(\d{8}-\d{6})-",l)
        if m: cur=dict(t=D.strptime(m[1],"%Y%m%d-%H%M%S").timestamp(),sel=None,alone=[],host=n);runs.append(cur);continue
        m=re.match(r"\[(\d+)s\] (.*)",l)
        if not m: continue
        t=int(m[1]);x=m[2]
        if x.startswith("quick: testing"): cur["sel"]=x[15:].split()
        elif x.startswith("testing:"): cur["t0"]=t
        elif "tests alone" in x: cur["s1"]=t; cur["alone"].append(int(re.search(r"\((\d+)s\)",x)[1]))
        elif re.search(r": tests ",x): cur["t1"]=t
    for r in runs:
        if "t1" not in r or "s1" not in r: continue
        a,b=at(r["t"]+r["t1"]-30,90),at(r["t"]+r["s1"]+60,90)
        if a is None or b is None or abs(b-a)>9000: continue
        r["d"]=b-a; r["sersel"]=[x for x in ser if r["sel"] is None or x in r["sel"]]; r["legs"]=len(r["alone"]); rowsall.append(r)
part=[r for r in rowsall if r["sel"] is not None]; full=[r for r in rowsall if r["sel"] is None]
for h in ("val","ender","newaudio"):
    f=[r for r in full if r["host"]==h]
    if f: print("full gates",h,len(f),"median alone-phase loss %d MB, per leg %d"%(st.median(r["d"] for r in f),st.median(r["d"]/r["legs"] for r in f)))
for h in ("val","ender","newaudio"):
    z=[r["d"]/r["legs"] for r in part if r["host"]==h and not r["sersel"]]
    if z: print("no serial tests selected",h,len(z),"median %d"%st.median(z))
print("serial test: loss per leg with it / without it (partial runs with some serial test)")
P=[r for r in part if r["sersel"]]
for x in ser:
    w=[r["d"]/r["legs"] for r in P if x in r["sersel"]]; o=[r["d"]/r["legs"] for r in P if x not in r["sersel"]]
    solo=[int(r["d"]/r["legs"]) for r in P if r["sersel"]==[x]]
    if w: print("  %-28s n=%3d with %+6d  without %+6d  only-this %s"%(x,len(w),st.median(w),st.median(o) if o else 0,sorted(solo)[-8:]))
