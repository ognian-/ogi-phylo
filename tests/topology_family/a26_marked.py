"""A26 compulsory-edge chart inputs, bidirectional messages and raw receipts."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import file_digest
from pathlib import Path
from subprocess import run
from a25_marked import ROOT,Panel,check,key,load,make,pack,parser,read,table
from a24_marked_union import binary as proj,gates

def inputs(data):
    p=Panel(data)
    old=data/'larch3-A25-B25.utnRMJaI/d6'
    for line in (ROOT/'publication/A25-B25/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (old/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'changed A25 receipt')
    p.previous={key(r):int(r['joint']) for r in read(old,'d6-ledgers.tsv')}
    p.fallback=[key(r) for r in read(old,'d6-menus.tsv') if r['soft']=='-']
    check(len(p.fallback)==37 and p.previous.keys()==p.prior.keys(),'changed domain')
    p.archive=old
    p.flat=[]
    p.factored=p.fallback.copy()
    for r in p.order:
        if r in p.fallback or not any(p.previous[j] for j in p.aliases[r]):continue
        parts,_,_=load(p.folder,*r)
        (p.flat if len(parts)==1 else p.factored).append(r)
    check((len(p.factored),len(p.flat))==(49,16),'changed positive menus')
    return p


def divided(panel,r):
    p,x,b=load(panel.folder,*r)
    _,ll,gg=make(p,x,b)
    slots=gates(p)
    n,k,_,_,offers,q,ids,_=panel.menu(r)
    deep=min(p)
    root=max(p)
    allports=2*root+1
    sides=[deep,allports^deep]
    factors=[]
    for owner,side in enumerate(sides):
        req={};demand=[0]*len(ids)
        loc=[v for v in p if (v!=deep)==bool(owner)]
        def orient(s):
            if s&side==s:return s
            check(s&deep==deep,'incompatible compulsory edge')
            return allports^s
        for v in loc:
            if v not in (root,deep):req[orient(v)]=0
            for mask,c in ll[v].items():
                s=orient(sum(t for j,t in enumerate(p[v]) if mask>>j&1))
                check(s not in req and s&side==s and s!=side,'invalid localized split')
                req[s]=sum(1<<ids.index(i) for i in c)
        for j,i in enumerate(ids):
            if i in gg:q[j]=proj(x[i],gg[i][1])
            z=q[j]
            m={v for v,ii in slots.items() if {1,2}<={z[t]for t in ii if t is not None}}
            check(m,'missing mixed vertex')
            tests=set(gg[i][3]) if i in gg else set()
            demand[j]=sum(1+(len(m)==1 or v in tests) for v in loc if v in m)
            payable=[v for v in loc if any(i in a for a in ll[v].values())]
            check(len(payable)<=1 and (not payable or payable[0] in m and
                                    (len(m)==1 or payable[0] in tests)),'repeated liability in a factor')
            if not demand[j]:
                check(not {1,2}<={u for l,u in enumerate(z) if side>>l&1},'unassigned mixed site')
        factors.append((side,dict(sorted(req.items())),demand))
    full=sum(sum(y) for s,g,y in factors)
    check(full==2*len(ids)+sum(g[0] for g in gg.values()),"missing price")
    f=[tuple(sum(1<<j for j,t in enumerate(tip) if t==z) for z in (1,2))for tip in zip(*q)]
    return (n,k,ids,offers,q,f,factors)


def axes(t,ref):
    n,k,ids,offers,q,forces,factors=t
    sites=(813,504,177,1665)
    if ref[0]==126:
        sites+=(1482,1491,2205,634,807,657,1842,2040,192,1551,717,1188)
    return [ids.index(i) for i in sites if i in ids]


def encode(t,ref):
    n,k,ids,offers,q,forces,factors=t
    lines=[f'{n+1} {k} {len(ids)} {len(offers)}']
    for x,y in forces:lines.append(f'{pack(x)} {pack(y)}')
    for h,u in offers:lines.append(f'{h} {pack(u)}')
    for s,req,d in factors:
        lines.append(f'{s} {len(req)}')
        lines.append(' '.join(map(str,d)))
        for v,g in req.items():lines.append(f'{v} {pack(g)}')
    lines.append(' '.join(map(str,axes(t,ref))))
    return '\n'.join(lines)+'\n'


def filename(r):
    return 'pairs-%d-%d.txt'%r


def acquire(panel,out,engine,workers):
    folder=out/'charts'
    folder.mkdir(exist_ok=True,parents=True)
    def emit(ref):
        request=encode(divided(panel,ref),ref)
        with (folder/filename(ref)).open('wb') as stream:
            run([engine],input=request.encode(),stdout=stream,check=True)
        return ref,(folder/filename(ref)).stat().st_size
    with ThreadPoolExecutor(workers) as pool:
        for ref,size in pool.map(emit,panel.factored):
            print(*ref,size,flush=True)


if __name__=='__main__':
    p=parser()
    p.add_argument('engine',type=Path)
    p.add_argument('--workers',type=int,default=1)
    a=p.parse_args()
    acquire(inputs(a.data),a.out,a.engine,a.workers)
