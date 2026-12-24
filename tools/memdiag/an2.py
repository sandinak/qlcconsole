import gzip,re,sys,statistics as st
from datetime import datetime as D
S=sys.argv[1]; n=sys.argv[2]
rows=[]
for l in gzip.open(f"{S}/mw/{n}.gz","rt"):
    p=l.rstrip("\n").split("|"); m=re.search(r"anon\s+(\d+) MB\s+compressed\s+(\d+) MB\s+swap\s+(\d+) MB\s+procs\s+(\d+)",p[2])
    if m and p[0].strip():
        a,c,s,o=map(int,m.groups()); rows.append((D.strptime(p[0],"%Y-%m-%d %H:%M:%S").timestamp(),a+c-o))
g=[]
for l in open(f"{S}/g/{n}.txt"):
    b,e,sz,su=l.rstrip("\n").split("|",3); m=re.match(r"\w+-(\d{8}-\d{6})",b)
    if m: g.append([D.strptime(m[1],"%Y%m%d-%H%M%S").timestamp(),float(e),[(b,su)]])
g.sort(); c=[]
for x in g:
    if x[1]-x[0]>5*3600: x[1]=x[0]+1800
    if c and x[0]-c[-1][1]<900: c[-1][1]=max(c[-1][1],x[1]); c[-1][2]+=x[2]
    else: c.append(x)
def med(a,b):
    v=[r[1] for r in rows if a<=r[0]<=b]; return st.median(v) if len(v)>=4 else None
for a,b,gs in c:
    p=med(a-900,a-30); q=med(b+120,b+900)
    if p is None or q is None: continue
    t=[re.search(r"tests\s+(\d+)/(\d+)",s) for _,s in gs]; nt=sum(int(m[1]) for m in t if m)
    qt=",".join(sorted({(re.search(r"qt=(\S+)",s) or [0,"?"])[1] for _,s in gs}))
    legs=sum(len(re.findall(r"configure\s",s)) for _,s in gs)
    miss=sum(int(m) for _,s in gs for m in re.findall(r"(\d+) misses",s))
    print(D.fromtimestamp(a).strftime("%m-%d %H:%M"),"h=%.1f"%((b-a)/3600),"gates",len(gs),"legs",legs,"tests",nt,"ccmiss",miss,"qt",qt,"| %d -> %d  d=%+d MB"%(p,q,q-p))
