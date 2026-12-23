"""Price named refinements with the exact two-sided binary Fitch response."""
from collections import defaultdict, Counter
from functools import lru_cache
from a17_marked_pilot import distribution,f
from a25_marked_prices import bits
from a26_marked import axes,check,divided,filename,inputs,parser,table

STAGES='prior matched cover port crossing hamming first four factors joint'


@lru_cache(maxsize=60000)
def combine(degree,red,blue,children):
    # Apply the named binary recurrence to exchangeable root messages.
    # An unforced message inserts freely into any rooted resolution.
    mixture={(red,blue,0):1}
    for child in children:
        temp=Counter()
        for (u,s,x) in child:
            for (a,b,t),y in mixture.items():
                temp[a+(u==1),b+(u==2),s+t]+=x*y
        mixture=temp
    out=Counter()
    for (a,b,t),weight in mixture.items():
        mult,rem=divmod(f(degree),f(a+b))
        check(not rem,'nonintegral wildcard extension')
        for u,s,x in distribution(a,b):
            out[u,s+t]+=weight*mult*x
    return tuple((u,s,x) for (u,s),x in sorted(out.items()))


def hierarchy(factor,chosen):
    side,arcs,_=factor
    cuts=[t for j,(t,g) in enumerate(arcs.items()) if not g or chosen>>j&1]
    check(not chosen>>len(arcs),'unknown cut')
    active={}
    mass=1
    nodes=[]
    for t in cuts+[side]:
        children=[k for k in active if t&k]
        check(all(t&k==k for k in children),'incompatible witness')
        direct=t-sum(children)
        count=direct.bit_count()+len(children)
        check(count>=2,'unary witness')
        mass*=f(count)
        nodes.append((count,tuple(v.bit_length()-1 for v in bits(direct)),
                      tuple(active.pop(k) for k in children)))
        active[t]=len(nodes)-1
    return nodes,mass


def curve(nodes,query):
    entries=[]
    for count,tips,children in nodes:
        values=[query[i] for i in tips]
        entries.append(combine(count,values.count(1),values.count(2),tuple(entries[i] for i in children)))
    return entries[-1]


@lru_cache(maxsize=150000)
def channels(items):
    nxt=max(t for u,t,x in items)+1
    out=[[0,0,0] for _ in range(nxt)]
    for u,t,x in items:
        out[t][0]+=x
        if u!=3:out[t][u]+=x
    cumulative=0
    values=[]
    for total,red,blue in out:
        cumulative+=total
        values.append((total,red,blue,cumulative))
    return tuple(values)


@lru_cache(maxsize=350000)
def affordable(left,right,cap):
    # At exactly cap, subtract pairs forcing different states across
    # the compulsory edge. At lower scores the edge is always affordable.
    if cap<0:return 0
    if cap>=len(left)+len(right)-1:return left[-1][3]*right[-1][3]
    total=0
    for s,(n,x,y,_) in enumerate(left):
        t=cap-s
        if t<0:break
        if t>=len(right):total+=n*right[-1][3]
        else:
            _,a,b,c=right[t]
            total+=n*c-x*b-y*a
    return total


def bank(factor,queries):
    @lru_cache(maxsize=None)
    def lookup(w):
        nodes,mass=hierarchy(factor,w)
        arrays=tuple(channels(curve(nodes,q)) for q in queries)
        check(all(a[-1][3]==mass for a in arrays),'lost refinements')
        return mass,arrays
    return lookup


def process(panel,folder,r):
    info=divided(panel,r)
    n,k,ids,offers,q,forces,factors=info
    requests=axes(info,r)
    queries=[q[j] for j in requests]
    check(queries,'empty control')
    left,right=[bank(t,queries) for t in factors]
    last=max(panel.meta[a]-k+len(panel.copies[a])-1 for a in panel.aliases[r])
    measured=[0]*(last+1)
    first=[0]*(last+1)
    four=[0]*(last+1)
    raw=Counter()
    rows=0
    with (folder/'charts'/filename(r)).open() as source:
        for line in source:
            if line.startswith('summary '):break
            x,y,d,*limits=map(int,line.split())
            check(len(limits)==len(queries) and d>=0,'wrong query count')
            a,u=left(x)
            b,v=right(y)
            mass=a*b
            raw[d]+=mass
            rows+=1
            for extra in range(min(d,last)+1):
                best=affordable(u[0],v[0],limits[0]-extra)
                first[extra]+=best
                for j in range(1,len(limits)):
                    if not best:break
                    if j==4:four[extra]+=best
                    best=min(best,affordable(u[j],v[j],limits[j]-extra))
                check(0<=best<=mass,'invalid score price')
                measured[extra]+=best
        check(not source.read(),'trailing chart records')
    fields=line.split()
    check(len(fields)==15 and fields[0]=='summary','missing factor summary')
    counts=[int(x) for x in fields[1:5]+fields[5::2]]
    stages=[list(map(int,s.split(','))) for s in fields[6::2]]
    check(counts[0]*counts[1]>=counts[2]*counts[3]>=counts[4] and
          counts[4:]==sorted(counts[4:],reverse=True) and counts[-1]==rows,'invalid counts')
    check(stages[-1]==[raw[i] for i in range(max(raw,default=0)+1)],'different volume')
    arms=[[sum(hist[i:]) for i in range(last+1)] for hist in stages]+[first,
          four if len(queries)>4 else measured,measured]
    for values in zip(*arms,strict=True):
        check(list(values)==sorted(values,reverse=True),'nonmonotone stage')
    prices=[]
    for a in panel.aliases[r]:
        prev=panel.previous[a]
        values=[prev]
        for volume in arms:
            fee=panel.ways[a]*sum(copies*volume[panel.meta[a]+j-k]
                                   for j,copies in enumerate(panel.copies[a]))
            values.append(min(prev,fee))
        prices.append((*a,*values))
    left.cache_clear()
    right.cache_clear()
    return (*r,*counts,','.join(str(ids[i]) for i in requests)),prices,[
        (*r,k,j,*values) for j,values in enumerate(zip(*arms,strict=True))]


def price(panel,folder,dest):
    census,receipts=[],[]
    ledger={r:(*r,*([v]*9)) for r,v in panel.previous.items()}
    for ref in panel.factored:
        row,active,volumes=process(panel,folder,ref)
        census.append(row)
        receipts.extend(volumes)
        ledger.update({r[:2]:r for r in active})
        print(*ref,row[-2],*[f'{sum(r[j] for r in active):.5g}' for j in (2,7,10)],flush=True)
    from a26_marked_flat import flat
    flat_menus=[]
    flat_volumes=[]
    for ref in panel.flat:
        row,active,volumes=flat(panel,ref)
        flat_menus.append(row)
        flat_volumes.extend(volumes)
        for b,c,_,exact,first,joint in active:
            ledger[b,c]=(*ledger[b,c],joint)
        print(*ref,'flat',row[-2],sum(r[-1] for r in active),flush=True)
    records=sorted(r if len(r)==12 else (*r,r[-1]) for r in ledger.values())
    table(dest/'d6-flat.tsv','box class soft matched covered queries',flat_menus)
    table(dest/'d6-flat-receipts.tsv','box class k extra covered first joint',flat_volumes)
    sums=[sum(t[i] for t in records) for i in range(2,12)]
    table(dest/'d6-menus.tsv','box class left right shortlisted_left shortlisted_right '+STAGES.split(' ',1)[1].split(' first')[0]+' queries',census)
    table(dest/'d6-receipts.tsv','box class k extra '+STAGES.split(' ',1)[1].split(' joint')[0],receipts)
    table(dest/'d6-ledgers.tsv','box class '+STAGES,records)
    table(dest/'d6-final.tsv','classes improved zero '+STAGES,
          [(len(records),sum(t[-1]<t[2] for t in records),sum(not t[-1] for t in records),*sums)])
    print(sums)


if __name__=='__main__':
    a=parser().parse_args()
    price(inputs(a.data),a.out,a.out)
