import gzip,re,sys,time,bisect
from datetime import datetime as D
S=sys.argv[1]
def ts(s): return D.strptime(s,"%Y-%m-%d %H:%M:%S").timestamp()
for n in ["ender","newaudio","evoms","val","dink"]:
    rows=[]
    for l in gzip.open(f"{S}/mw/{n}.gz","rt"):
        p=l.rstrip("\n").split("|")
        if len(p)<7 or not p[0].strip(): continue
        m=re.search(r"anon\s+(\d+) MB\s+compressed\s+(\d+) MB\s+swap\s+(\d+) MB\s+procs\s+(\d+)",p[2])
        rows.append((ts(p[0]),float(re.sub("[^0-9.]","",p[1]) or 0),*(map(int,m.groups()) if m else (None,)*4),int(p[5] or 0),int(p[6] or 0)))
    g=[]
    for l in open(f"{S}/g/{n}.txt"):
        b,e,sz,su=l.rstrip("\n").split("|",3)
        m=re.match(r"\w+-(\d{8}-\d{6})",b)
        if m: g.append((D.strptime(m[1],"%Y%m%d-%H%M%S").timestamp(),float(e),b,su))
    g.sort(); print("=====",n,len(rows),"min samples,",len(g),"gates")
    if rows[0][2] is None: print("no orphan column; swap only"); 
    # unowned without swap added: anon+comp-procs
    boots=[0]
    for i in range(1,len(rows)):
        if rows[i][0]-rows[i-1][0]>150 and rows[i][1]<rows[i-1][1]-300 or (rows[i][2] is not None and rows[i-1][2] and rows[i][3]<rows[i-1][3]*0.3 and rows[i-1][3]>2000): boots.append(i)
    boots.append(len(rows))
    f=lambda r:r[2]+r[3]-r[5] if r[2] is not None else r[1]
    for a,b in zip(boots,boots[1:]):
        seg=rows[a:b]
        if len(seg)<120: continue
        ing=lambda t:any(x[0]<=t<=x[1] for x in g)
        dg=di=0;hg=hi=0
        for u,v in zip(seg,seg[1:]):
            dt=v[0]-u[0]
            if dt>300: continue
            d=f(v)-f(u)
            if ing(v[0]): dg+=d;hg+=dt
            else: di+=d;hi+=dt
        import statistics as st
        print(D.fromtimestamp(seg[0][0]).strftime("%m-%d %H:%M"),"->",D.fromtimestamp(seg[-1][0]).strftime("%m-%d %H:%M"),"unowned(no swap) first/last hour median %d -> %d MB"%(st.median(map(f,seg[:60])),st.median(map(f,seg[-60:]))),"| gate h %.1f d %d MB | idle h %.1f d %d MB"%(hg/3600,dg,hi/3600,di),"| ngates",sum(seg[0][0]<=x[0]<=seg[-1][0] for x in g))
