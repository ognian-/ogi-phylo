"""Price simultaneous Fitch score and boundary-mask profiles for d6."""
from collections import Counter
import heapq
from functools import lru_cache
from hashlib import file_digest
from subprocess import check_output

from a26_marked import ROOT,axes,check,divided,encode,filename,inputs,key,read,table
from a26_marked_prices import affordable,bank,hierarchy


def pack(values,width):
    return sum(v<<(j*width) for j,v in enumerate(values))


def profiles(engine,queries,caps,menus):
    """Return all bounded simultaneous responses in one native pass."""
    check(1<=len(caps)==len(queries)<=4,'bad profile dimension')
    leaves=[pack(z,2) for z in zip(*queries,strict=True)]
    lines=[' '.join(map(str,(len(caps),*caps)))]
    for nodes in menus.values():
        lines.append(str(len(nodes)))
        for degree,tips,children in nodes:
            check(degree==len(tips)+len(children)<=29,'profile too wide')
            lines.append(' '.join(map(str,(len(tips),len(children),*(leaves[i] for i in tips),*children))))
    raw=check_output([engine],input=('\n'.join(lines)+'\n').encode()).splitlines()
    out={}
    for w,line in zip(menus,raw,strict=True):
        n,*values=map(int,line.split())
        it=iter(values)
        items=tuple(zip(it,it,it,strict=True))
        check(len(items)==n,'truncated response')
        out[w]=items
    return out


# The final site in both panels crosses the middle edge. Compute its
# conditional response after simultaneous local tests, then convolve.
LEFT=(813,807,2205)
RIGHT=(1551,717,192,2205)
LIMITS=((3,4,4),(3,3,3,3))
EXTRA=LEFT+RIGHT[:-1]+(657,2040,1491)
STAGES='previous axes product blocks port local joint'
ROWS_PER_MENU=10000
TARGET=(126,205,209,214,204,134)


@lru_cache(maxsize=100000)
def best(ch):
    # All minimizing states, including each state of a tied root.
    for j,(n,a,b,_) in enumerate(ch):
        if n:return j, int(n>b)+2*(n>a)
    raise ValueError('empty opposite hierarchy')


@lru_cache(maxsize=250000)
def separate(x,y,cap):
    a=affordable(x,y,cap)
    def local(h,item):
        cost,mask=item
        j=cap-cost
        if j<0:return 0
        if j>=len(h):return h[-1][-1]
        _,red,blue,all_=h[j]
        return all_-(red if mask==2 else blue if mask==1 else 0)
    return a,local(x,best(y)),local(y,best(x))


def reduce_profile(profile,limits,terms):
    """Keep the shared root state after the other necessary tests."""
    if any(t>m for (t,u),m in zip(terms,limits,strict=True)):
        return None
    bucket=Counter()
    for mask,score,w in profile:
        if all((score>>(4*j)&15)+int(not ((mask>>(2*j))&u))<=cap
               for j,(cap,u) in enumerate(terms)):
            bucket[mask>>(2*(len(terms)-1)),score>>(4*(len(terms)-1))]+=w
    return tuple((m,s,c)for (m,s),c in sorted(bucket.items()))


def block(engine,factor,words,queries,indices,limits):
    menus={w:hierarchy(factor,w)[0] for w in sorted(words)}
    response=profiles(engine,[queries[i] for i in indices],limits,menus)
    @lru_cache(maxsize=100000)
    def lookup(w,terms):
        return reduce_profile(response[w],limits,terms)
    return lookup


@lru_cache(maxsize=200000)
def join(left,right,cap):
    return sum(a*b for u,s,a in left for v,t,b in right if s+t+int(not u&v)<=cap)


def chart(panel,ref,info,engine):
    req=axes(info,ref)
    ids=info[2]
    all_=req+[ids.index(j) for j in EXTRA if j in ids and ids.index(j) not in req]
    old=panel.a26/'charts'/filename(ref)
    if req==all_:
        raw=old.read_bytes().splitlines()
    else:
        text=encode(info,ref).splitlines()
        text[-1]=' '.join(map(str,all_))
        raw=check_output([engine],input=('\n'.join(text)+'\n').encode()).splitlines()
        with old.open('rb') as stream:
            for a,b in zip(raw,stream,strict=True):
                check(a==b.rstrip() or a.startswith(b.rstrip()+b' '),'different A26 receipt')
    summary=raw.pop().split()
    check(summary[0]==b'summary' and int(summary[-2])==len(raw),'missing witnesses')
    return raw,[ids[i] for i in all_],len(req)


def price(panel,ref,engine,collector,logs):
    info=divided(panel,ref)
    _,k,ids,_,q,_,factors=info
    raw,sites,initial=chart(panel,ref,info,collector)
    queries=[q[ids.index(s)] for s in sites]
    left,right=[bank(f,queries) for f in factors]
    pair=tuple(tuple(sites.index(s)for s in group)for group in (LEFT,RIGHT))
    check(pair[0][-1]==pair[1][-1] and sites[pair[0][-1]]==2205,'lost shared coordinate')
    lr=[set(),set()]
    for line in raw:
        x,y,_=line.split(None,2)
        lr[0].add(int(x))
        lr[1].add(int(y))
    print(*ref,len(raw),*[len(z) for z in lr],flush=True)
    jobs=[block(engine,f,ws,queries,ii,limit)
          for f,ws,ii,limit in zip(factors,lr,pair,LIMITS,strict=True)]
    print(*ref,'profiles ready',flush=True)
    last=max(panel.meta[a]-k+len(panel.copies[a])-1 for a in panel.aliases[ref])
    volumes=[[0]*5 for _ in range(last+1)]
    census=[0]*4
    top=[]
    weights=Counter()
    for alias in panel.aliases[ref]:
        for i,copies in enumerate(panel.copies[alias]):
            weights[panel.meta[alias]+i-k]+=panel.ways[alias]*copies
    for line in raw:
        x,y,d,*limits=map(int,line.split())
        a,u=left(x)
        b,v=right(y)
        check(d>=0 and len(limits)==len(sites),'bad chart row')
        for extra in range(min(d,last)+1):
            amounts=volumes[extra]
            px,py,score=a,b,a*b
            caps=[t-extra for t in limits]
            for i,(l,r,cap) in enumerate(zip(u,v,caps)):
                both,lx,ry=separate(l,r,cap)
                if both<score:score=both
                if lx<px:px=lx
                if ry<py:py=ry
                if i+1==initial:amounts[0]+=score
            amounts[1]+=score
            product=min(px*py,score)
            amounts[2]+=product
            if not product:continue
            local=[]
            for w,other,indices,job in zip((x,y),(v,u),pair,jobs):
                terms=[]
                for i in indices:
                    step,endpoint=best(other[i])
                    terms.append((caps[i]-step,endpoint))
                local.append(job(w,tuple(terms)))
            m,n=local
            census[int(m is not None)+2*int(n is not None)]+=1
            if m is not None:px=min(px,sum(z[-1]for z in m))
            if n is not None:py=min(py,sum(z[-1]for z in n))
            blocks=min(product,px*py)
            amounts[3]+=blocks
            if m is not None and n is not None:
                blocks=min(blocks,join(m,n,caps[pair[0][-1]]))
            amounts[4]+=blocks
            if ref[0]==126 and blocks and weights[extra]:
                item=(blocks*weights[extra],x,y,extra,blocks)
                if len(top)<ROWS_PER_MENU:heapq.heappush(top,item)
                elif item>top[0]:heapq.heapreplace(top,item)
    for values in volumes:values.extend([values[-1]]*2)
    if top:
        from a27_marked_budget import refine
        logs.extend([(*ref,*r) for r in refine(engine,info,top,volumes)])
    for job in jobs:job.cache_clear()
    left.cache_clear()
    right.cache_clear()
    print(*ref,'volumes',*[f'{x:.5e}'for x in volumes[0]],flush=True)
    return (*ref,len(raw),*(len(z)for z in lr),*census,','.join(map(str,sites))),[
        (*ref,k,j,*values)for j,values in enumerate(volumes)]


def setup(data):
    p=inputs(data)
    p.a26=data/'larch3-A26-B26.aSa3Lwr5/d6'
    for line in (ROOT/'publication/A26-B26/d6-marked.sha256').read_text().splitlines():
        digest,name=line.split()
        with (p.a26/name).open('rb') as f:
            check(file_digest(f,'sha256').hexdigest()==digest,'different A26 premise')
    p.baseline={key(r):int(r['joint']) for r in read(p.a26,'d6-ledgers.tsv')}
    p.test=[ref for ref in p.factored if ref[0] in TARGET and
            any(p.baseline[a]for a in p.aliases[ref])]
    p.flat_targets=[r for r in p.flat if any(p.baseline[a]for a in p.aliases[r])]
    check(len(p.test)==17 and p.flat_targets==[(112,2),(112,4)],'different d6 menu list')
    return p


def publish(p,out,menus,receipts,logs):
    table(out/'d6-menus.tsv','box class rows left right neither left_only right_only both queries',sorted(menus))
    table(out/'d6-receipts.tsv','box class k extra '+STAGES,sorted(receipts))
    table(out/'d6-budget.tsv','box class left right extra port room local joint',sorted(logs))
    costs={(b,c,j):values for b,c,k,j,*values in receipts}
    ledger=[]
    for a,v in sorted(p.baseline.items()):
        r=p.refs[a]
        values=[v]*len(STAGES.split())
        if r in p.test+p.flat_targets:
            k=min(p.meta[z] for z in p.aliases[r])
            price=[0]*len(values)
            for i,copies in enumerate(p.copies[a]):
                for h,volume in enumerate(costs[(*r,p.meta[a]+i-k)]):
                    price[h]+=volume*p.ways[a]*copies
            values=list(map(min,values,price))
            check(values[0]==v,'missing prior volume')
        ledger.append((*a,*values))
    table(out/'d6-ledgers.tsv','box class '+STAGES,ledger)
    totals=[sum(t[i] for t in ledger) for i in range(2,len(ledger[0]))]
    table(out/'d6-final.tsv','classes improved zero '+STAGES,
          [(len(ledger),sum(t[-1]<t[2] for t in ledger),sum(not t[-1] for t in ledger),*totals)])
    print('d6 upper',totals[-1],flush=True)


def run(p,out,engine,collector):
    from a27_marked_flat import flat
    menus,receipts,logs=[],[],[]
    for ref in p.test+p.flat_targets:
        row,active=(price(p,ref,engine,collector,logs) if ref in p.test
                    else flat(p,ref,engine))
        menus.append(row)
        receipts.extend(active)
    publish(p,out,menus,receipts,logs)
