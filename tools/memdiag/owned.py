import re,sys,glob
def sz(v):
    m=re.match(r"([\d.]+)([BKMGT]?)",v); return float(m[1])*{"B":2**-20,"K":2**-10,"M":1,"G":1024,"T":2**20,"":2**-20}[m[2]] if m else 0
for f in sorted(sys.argv[1:]):
    t=open(f,errors="replace").read(); pg=int(re.search(r"page size of (\d+)",t)[1])/2**20
    g=lambda k:int(re.search(k+r":\s+(\d+)",t)[1])*pg
    top=t.split("@@top")[1].split("@@lsof")[0]; mem=cm=0;big=[]
    for l in top.splitlines():
        p=l.split(None,4)
        if len(p)==5 and p[0].isdigit(): mem+=sz(p[1]);cm+=sz(p[2])
    a=g("Anonymous pages");c=g("Pages stored in compressor");o=g("Pages occupied by compressor");sw=re.search(r"used = ([\d.]+)M",t)[1]
    pc=re.search(r"vm.compressor.pages_compressed: (\d+)",t)
    print("%-22s anon %6d stored %6d occ %6d swap %6s | procs mem %6d cmprs %6d | unowned total %6d: resident %6d compressed %6d | sysctl pages_compressed %s"%(f[5:-4],a,c,o,sw,mem,cm,a+c-mem,a-(mem-cm),c-cm,int(int(pc[1])*pg) if pc else None))
