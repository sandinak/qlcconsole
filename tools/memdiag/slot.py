import sys; S=sys.argv[1]
import os; exec(open(os.path.dirname(os.path.abspath(__file__))+"/bytest.py").read().split("part=[r")[0])
import numpy as np
for h in ("val","newaudio","ender"):
    T={}
    for l in open(f"{S}/times-{h}.txt"):
        p=l.split()
        if len(p)>=2 and p[0].isdigit(): T[p[1]]=float(p[0])
    order=sorted([x for x in ser if x in T],key=lambda x:(-T[x],x)); tot=sum(T[x] for x in order)
    R=[]
    for l in gzip.open(f"{S}/mw/{h}.gz","rt"):
        p=l.rstrip("\n").split("|"); m=re.search(r"anon\s+(\d+) MB\s+compressed\s+(\d+) MB\s+swap\s+(\d+) MB\s+procs\s+(\d+)",p[2])
        if m and p[0].strip(): a,c,s,o=map(int,m.groups()); R.append((D.strptime(p[0],"%Y-%m-%d %H:%M:%S").timestamp(),a+c-o))
    agg={};X=[];Y=[]
    for r in rowsall:
        if r["host"]!=h or r["sel"] is not None: continue
        t=r["t"]+r["t1"]; W=[]
        for leg in r["alone"]:
            k=leg/tot
            for x in order: W.append((t,t+T[x]*k,x)); t+=T[x]*k
        pts=[q for q in R if r["t"]+r["t1"]-30<=q[0]<=r["t"]+r["s1"]+90]
        for u,v in zip(pts,pts[1:]):
            y=v[1]-u[1]
            if v[0]-u[0]>200 or abs(y)>5000: continue
            sec={x:0 for x in order}
            for a,b,x in W: sec[x]+=max(0,min(b,v[0])-max(a,u[0]))
            X.append([sec[x]/60 for x in order]);Y.append(y)
            j=max(sec,key=sec.get); agg.setdefault(j if sec[j]>5 else "none",[]).append(y)
    print("==",h,"minutes",len(Y),"alone per leg %ds"%tot)
    for x,v in sorted(agg.items(),key=lambda kv:-sum(kv[1]))[:9]: print("  %-28s %4ds  minutes %3d  sum %+7d MB  mean/min %+5d median %+5d"%(x,T.get(x,0),len(v),sum(v),sum(v)/len(v),st.median(v)))
