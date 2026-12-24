import gzip,re,sys,statistics as st
from datetime import datetime as D
S=sys.argv[1]
for n in ("val","ender","newaudio"):
    R=[]
    for l in gzip.open(f"{S}/mw/{n}.gz","rt"):
        p=l.rstrip("\n").split("|"); m=re.search(r"anon\s+(\d+) MB\s+compressed\s+(\d+) MB\s+swap\s+(\d+) MB\s+procs\s+(\d+)",p[2])
        if m and p[0].strip():
            a,c,s,o=map(int,m.groups()); R.append((D.strptime(p[0],"%Y-%m-%d %H:%M:%S").timestamp(),a+c-o))
    runs=[]; cur=None
    for l in gzip.open(f"{S}/gl/{n}.gz","rt",errors="replace"):
        m=re.match(r"@@ \./\w+-(\d{8}-\d{6})-",l)
        if m: cur=[D.strptime(m[1],"%Y%m%d-%H%M%S").timestamp(),{}]; runs.append(cur); continue
        m=re.match(r"\[(\d+)s\] (.*)",l)
        if not m: continue
        t=int(m[1]);x=m[2];d=cur[1]
        if x.startswith("building"): d["b0"]=t
        elif " built (" in x: d["b1"]=t
        elif x.startswith("testing:"): d["t0"]=t
        elif "tests alone" in x: d["s1"]=t; d.setdefault("s0",d.get("t1",t))
        elif re.search(r": tests ",x): d["t1"]=t
        mm=re.search(r"(\d+) misses",x)
        if mm: d["miss"]=int(mm[1])
    runs.sort(key=lambda r:r[0])
    def at(t,w=150):
        v=[y for x,y in R if abs(x-t)<=w]; return st.median(v) if v else None
    tot={}
    for i,(t,d) in enumerate(runs):
        ov=any(j!=i and "b0" in e and u<t+d.get("s1",d.get("b1",0)) and t<u+e.get("s1",e.get("b1",0)) for j,(u,e) in enumerate(runs[max(0,i-3):i+4],max(0,i-3)))
        for ph,a,b in (("build","b0","b1"),("tests","t0","t1"),("alone","s0","s1")):
            if a in d and b in d and d[b]-d[a]>=360 and not ov:
                x,y=at(t+d[a]-60,90),at(t+d[b]+30,90)
                if x is None or y is None or abs(y-x)>15000: continue
                tot.setdefault(ph,[]).append((y-x,(d[b]-d[a])/3600,d.get("miss",0)))
    print("==",n,"runs with phases",sum("b0" in r[1] for r in runs))
    for ph,v in tot.items():
        s=sorted(x[0] for x in v); print("  %-6s n=%3d  hours %5.1f  total %+7d MB  median %+6d MB per phase  rate %+5.0f MB/h  rises %d/%d  quartiles %d..%d"%(ph,len(v),sum(x[1] for x in v),sum(s),st.median(s),sum(s)/sum(x[1] for x in v),sum(x>0 for x in s),len(s),s[len(s)//4],s[3*len(s)//4]))
