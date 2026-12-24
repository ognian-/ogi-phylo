"""Rank omitted single-site payments on the retained A32 witness rows.

Weights are exposure indicators. The pair distribution here precedes
all other filters, so these numbers confer no exclusion on a witness.
"""
from collections import Counter
from functools import lru_cache
from heapq import nlargest
from pathlib import Path
import sys

from a26_marked import check,table
from a26_marked_check import rebuild
from a26_marked_prices import curve,hierarchy
from a28_d6 import MENUS,weights
from a31_d6 import LEFT,RIGHT
from a33_d6 import premises


def candidates(p):
    fees={r:weights(p,r)for r in MENUS}
    with (p.a32/'d6-rows.tsv').open()as stream:
        next(stream)
        for line in stream:
            b,c,i,x,y,e=map(int,line.split(None,6)[:6])
            yield int(line.rsplit(None,1)[-1])*fees[b,c][e],(b,c),i,x,y,e


@lru_cache(maxsize=60000)
def reading(dist,assigned):
    best=min(t for m,t,n in dist)
    mask=0
    for m,t,n in dist:
        if t==best:mask|=m
    return (dist,best,mask,max(assigned,best))


@lru_cache(maxsize=100000)
def compare(l,r,seen):
    left,a,m,lfee=l
    right,b,n,rfee=r
    fee=max(lfee+rfee,a+b+int(not m&n))
    def whole(x,y):
        return max(fee,x[1]+y[1]+int(not x[0]&y[0]))
    hits=[0,0,0]
    for x in left:
        u=x if seen&1 else (m,a)
        for y in right:
            v=y if seen&2 else (n,b)
            baseline=whole(u,v)
            for k,(i,j)in enumerate(((x,v),(u,y),(x,y))):
                if whole(i,j)>baseline:hits[k]+=x[2]*y[2]
    return hits


def screen(p,infos,limit=16384):
    @lru_cache(maxsize=None)
    def side(r,j,w):
        *_,q,forces,factors=infos[r]
        h,v=hierarchy(factors[j],w)
        _,fees=rebuild(factors[j],w,q)
        d=[reading(curve(h,col),fee)for col,fee in zip(q,fees,strict=True)]
        check(all(sum(n for m,t,n in a[0])==v for a in d),'different one-site volume')
        return v,d
    rank=Counter()
    census=Counter()
    seen={i:int(i in LEFT)+2*int(i in RIGHT+(1842,634,2040))for r in MENUS for i in infos[r][2]}
    volume=0
    for money,r,i,x,y,e in nlargest(limit,candidates(p)):
        u,a=side(r,0,x)
        v,b=side(r,1,y)
        volume+=money
        for site,l,t in zip(infos[r][2],a,b,strict=True):
            for j,hits in enumerate(compare(l,t,seen[site])):
                if hits:
                    rank[site,j]+=money*hits//(u*v)
                    census[site,j]+=1
    print('d6 pressure sample',limit,volume,flush=True)
    for j in range(3):
        order=sorted((s for s in seen if rank[s,j]),key=lambda s:(-rank[s,j],s))
        for i,s in enumerate(order,1):
            yield (('left','right','both')[j],i,s,seen[s],census[s,j],rank[s,j],limit,volume)


if __name__=='__main__':
    out,data=map(Path,sys.argv[1:])
    p,infos=premises(data)
    table(out/'d6-pressure.tsv','test rank site observed hits pressure sample weight',
          list(screen(p,infos)))
