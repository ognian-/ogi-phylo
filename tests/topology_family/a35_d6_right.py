"""Use all coordinates on inexpensive detached right hierarchies."""
from collections import Counter
from functools import lru_cache

from a26_marked import check,table,read
from a26_marked_prices import hierarchy
from a31_d6 import RIGHT
from a32_d6 import cells
from a34_d6_right import SITES
from a35_d6_star import pack
from a35_d6 import columns


def inventory(infos,quotes,contexts):
    costs=Counter()
    domain={}
    mandatory=set()
    for t,c in zip(quotes,contexts,strict=True):
        k=t.r,t.y
        v=t.previous*t.weight
        costs[k]+=v
        info=infos[t.r]
        if k not in domain:
            g,n=hierarchy(info[-1][1],t.y)
            domain[k]=(g,n,t.rhs,t.extended,c.R[6])
        if t.focus:mandatory.add(k)
    ranking=[]
    for rank,k in enumerate(sorted(domain,key=lambda k:(-costs[k],k)),1):
        tree,n,h,ext,soft=domain[k]
        degree=max(u for u,t,c in tree)
        ranking.append((rank,k,tree,n,h,ext,soft,degree,costs[k],k in mandatory))
    return ranking


def selected(ranking):
    return [t for t in ranking if t[-1]or t[0]<=256 and t[7]<=7 and t[3]<=500000]


def measure(info,tree,reverse):
    ids,q=info[2],info[4]
    sites=columns(info)
    colors=[q[ids.index(s)]for s in sites]
    packed=[pack(2,row)for row in zip(*colors,strict=True)]
    # A single common internal color bounds a binary Fitch score by
    # half the number of tips, so four bits suffice here.
    check(sum(len(t)for d,t,c in tree)<=31,'wide right scores')
    width=len(sites)
    ones=pack(2,[1]*width)
    @lru_cache(maxsize=16384)
    def delta(m):
        return pack(4,[m>>(2*j)&1 for j in range(width)])
    menus=[]
    products=count=0
    for degree,tips,children in tree:
        check(1<degree<=7,'unexpected right degree')
        blocks=[{(packed[t],0):1}for t in tips]+[menus[k]for k in children]
        part={1<<i:group for i,group in enumerate(blocks)}
        for mask in range(1,1<<degree):
            if mask in part:continue
            entries=Counter()
            anchor=(1<<(mask.bit_length()-1))if reverse else mask&-mask
            j=(mask-1)&mask
            while j:
                if j&anchor:
                    a,b=part[j],part[j^mask]
                    products+=len(a)*len(b)
                    for (m,s),v in a.items():
                        for (n,t),u in b.items():
                            common=m&n
                            missing=ones&~(common|(common>>1))
                            root=common|((m|n)&(3*missing)if reverse else 3*missing)
                            entries[root,s+t+delta(missing)]+=u*v
                j=(j-1)&mask
            part[mask]=entries
            count+=len(entries)
        menus.append(part[(1<<degree)-1])
    delta.cache_clear()
    return menus[-1],count,products


def acquire(p,infos,ranking,target,reverse=False):
    selected_=selected(ranking)
    old={t[4]for t in selected_ if t[5]<0}
    wide={t[5]for t in selected_ if t[5]>=0}
    with (p.a31/'d6-right.txt').open()as stream:
        first={i:cells(line)for i,line in enumerate(stream)if i in old}
    with (p.a34/'d6-wider.txt').open()as stream:
        second={i:cells(line)for i,line in enumerate(stream)if i in wide}
    stats=[]
    with (target/'d6-right.txt').open('w')as stream:
        for i,(rank,(r,y),tree,n,h,b,soft,degree,weight,required)in enumerate(selected_):
            info=infos[r]
            result,total,work=measure(info,tree,reverse)
            sites=columns(info)
            expected=first[h]if b<0 else second[b]
            indices=[sites.index(s)for s in (RIGHT if b<0 else SITES)]
            reduced=Counter()
            observations=[]
            ids=set()
            for (m,s),v in sorted(result.items()):
                a=pack(2,[m>>(2*k)&3 for k in indices])
                d=pack(4,[s>>(4*k)&15 for k in indices])
                reduced[a,d]+=v
                obs=tuple(((s>>(4*k)&15)*4+(m>>(2*k)&3))for k in range(len(sites)))
                ids.update(k for k,o in enumerate(obs) if o!=soft[k])
                observations.append((obs,v))
            check(reduced==expected and sum(result.values())==n,'incorrect right projection')
            kept=sorted(ids)
            print(len(kept),*kept,len(observations),
                  *(w for obs,v in observations for w in (*(obs[k]for k in kept),v)),file=stream)
            stats.append((i,rank,*r,y,h,b,int(required),weight,degree,n,len(kept),
                          len(observations),total,work))
            if i%50==0:print('right',i,rank,len(result),work,flush=True)
    table(target/'d6-right.tsv','profile rank box class right rhs wider focus weight degree '
          'volume varying cells subcells products',stats)
    return {(r,y):i for i,(rank,(r,y),*_)in enumerate(selected_)}
