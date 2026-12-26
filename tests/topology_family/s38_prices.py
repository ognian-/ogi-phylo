"""Minimum four-site price libraries. The certificates use integer arithmetic only.

Each witness is (support mask, site caps). The last comparison allows *real*
prices of unbounded height, without assuming closure under permutation.
"""
from collections import Counter
from functools import cache
from itertools import permutations, product
from math import gcd
from pathlib import Path
import sys
from optimal import check
from s38_floors import bits
from a38_vectors import decode,proved,string
from t29_live_open import save

# All 24 permutations of an example are also physical cases.
UNRESTRICTED=((6027,(3,2,1,3)),(22443,(3,2,2,3)),(5887,(3,3,2,2)))
BOUNDED=((5803,(2,2,2,2)),(5887,(2,2,4,2)),(5887,(2,3,3,2)),(6027,(3,2,1,3)),
         (6399,(3,3,3,1)),(8177,(1,2,4,4)),(8177,(2,2,3,3)),(8177,(2,3,2,2)))


def libraries():
    def orbit(*keys):
        return sorted({v for k in keys for v in permutations(map(int,k))})
    return {
        4:orbit('1113','1122','1124','2223','2233'),
        5:orbit('1113','1124','2223','3355'),
        7:orbit('2237','4477','2223'),
        11:sorted(set(permutations((3,3,5,11))))+[
               (6,6,10,11),(6,10,6,11),(6,11,6,10),(10,6,6,11),
               (6,11,10,6),(11,6,10,6),(10,11,6,6),(7,8,11,7),(11,7,8,7)]
    }


def dot(x,y):
    return x[0]*y[0]+x[1]*y[1]+x[2]*y[2]+x[3]*y[3]


def deltas(front,cap):
    # A nonnegative deviation with at least one positive entry is automatic
    # at positive prices. A zero price would test a proper projection.
    result=set()
    for row in front:
        d=tuple(x-y for x,y in zip(row,cap,strict=True))
        check(max(d)>0,'admissible cap')
        if min(d)>=0:continue
        g=gcd(*d)
        result.add(tuple(x//g for x in d))
    return tuple(sorted(result))


def examples(catalogue,keys):
    seen={}
    for w,x in keys:
        for perm in permutations(range(4)):
            def image(word):
                return sum((word>>i&1)<<j for j,i in enumerate(perm))
            mask=sum(1<<image(i)for i in bits(w))
            cap=tuple(x[i]for i in perm)
            front,failures=catalogue[mask]
            check(failures[cap],'not a linearly detectable obstruction')
            d=deltas(front,cap)
            seen.setdefault(d,(mask,cap))
    return list(seen),list(seen.values())


def height_limit(k,rows):
    # A test covers a failed cap iff it is strictly positive against
    # every deviation. A nonprimitive test repeats the same comparisons.
    actions=set()
    tests=0
    for p in product(range(1,k+1),repeat=4):
        if gcd(*p)!=1:continue
        tests+=1
        mask=0
        for i,r in enumerate(rows):
            if all(dot(x,p)>0 for x in r):mask|=1<<i
        if mask:actions.add(mask)
    return actions,tests


def unrestricted(catalogue):
    # Three example types. The two high coordinates in A are strictly
    # ordered. B determines an unordered pair. C identifies a peak i
    # and marks another coordinate j, with no ordering required for j.
    bands={}
    trace=[]
    for group,(w,x),peaks in zip('ABC',UNRESTRICTED,((2,1),(1,2),(3,2)),strict=True):
        for perm in permutations(range(4)):
            i,j=map(perm.index,peaks)
            if group=='B' and i>j:i,j=j,i
            target=group,i,j
            v=tuple(x[r]for r in perm)
            mask=sum(1<<sum((q>>k&1)<<l for l,k in enumerate(perm))for q in bits(w))
            front,failed=catalogue[mask]
            check(failed[v],'inadmissible witness')
            diffs=deltas(front,v)
            # A separating price must be positive against every listed
            # direction. Verify the terms used in the public proof.
            def term(pos,neg):
                d=tuple(pos.count(z)-neg.count(z)for z in range(4))
                check(d in diffs,'missing inequality '+str((target,d)))
            for a,b in permutations(z for z in range(4)if z not in (i,j)):
                if group=='A':
                    term([j],[a])
                    term([i],[j,a])
                    term([i],[a,a,b])
                elif group=='B':
                    for r,s in [(i,j),(j,i)]:
                        term([r],[a])
                        term([a,a,b],[r])
                        term([r,r],[s,a])
                else:
                    for z in (a,j):
                        term([i],[z])
                        term([z,z],[i])
                    term([i,j],[a,a])
            if target not in bands:
                trace.append(dict(family=group,first=i,second=j,support=mask,caps=string(v)))
                bands[target]=1<<len(bands)
    # A cannot share a test. Different B cannot share one either.
    # B can read only one of its two C incidences. Otherwise one test
    # can read at most the three C incidences with a common peak.
    actions=set()
    for (group,i,j),b in bands.items():
        if group=='A':actions.add(b)
        if group=='B':
            actions.add(b|bands['C',i,j])
            actions.add(b|bands['C',j,i])
    for i in range(4):
        actions.add(sum(bands['C',i,j]for j in range(4)if j!=i))
    check((len(bands),len(actions))==(30,28),'missing witness type')
    return actions,trace


def pareto(collection):
    kept=[]
    for mask in sorted(set(collection),key=lambda v:(-v.bit_count(),v)):
        if not any(mask&x==mask for x in kept):kept.append(mask)
    return tuple(kept)


def minimum(n,actions):
    # Every demand must be covered. At each step select one remaining
    # demand, then try each maximal action covering that demand.
    all_cases=(1<<n)-1
    maximal_actions=pareto(actions)
    if any(not any(x>>j&1 for x in maximal_actions)for j in range(n)):
        return 0,len(maximal_actions),0
    options=[tuple(x for x in maximal_actions if x>>j&1)for j in range(n)]
    order=sorted(range(n),key=lambda i:(len(options[i]),-sum(x.bit_count()for x in options[i]),i))
    @cache
    def search(todo):
        if not todo:return 0
        j=next(i for i in order if todo>>i&1)
        return 1+min(search(todo^x)for x in pareto(todo&z for z in options[j]))
    cost=search(all_cases)
    states=search.cache_info().currsize
    search.cache_clear()
    return cost,len(maximal_actions),states


def verify(catalogue,dest):
    evidence=[]
    panels=libraries()
    tally={k:Counter()for k in panels}
    for _,(front,failures)in sorted(catalogue.items()):
        for k,rates in panels.items():
            prices={}
            for cap,positive in failures.items():
                if not positive:continue
                for p in rates:
                    if p not in prices:prices[p]=proved(front,p)
                    if dot(p,cap)<prices[p]:
                        tally[k][p]+=1
                        break
                else:raise ValueError((k,cap,'uncaught'))
    for k,rates in panels.items():
        check(set(tally[k])==set(rates) and sum(tally[k].values())==55572,'incomplete panel')
        for p in rates:evidence.append(dict(maximum=k,direction=string(p),first=tally[k][p]))
    save(dest/'s38-sites-libraries.tsv',evidence)
    data=[]
    real,witnesses=unrestricted(catalogue)
    save(dest/'s38-sites-price-real.tsv',witnesses)
    rows,names=examples(catalogue,BOUNDED)
    cases=[dict(index=i,support=w,caps=string(v),directions=len(rows[i]))for i,(w,v)in enumerate(names)]
    for b,header in ((3,None),(4,4),(6,5),(10,7),('unbounded',11)):
        if b=='unbounded':actions,num,n=real,'-',len(witnesses)
        else:
            actions,num=height_limit(b,rows)
            n=len(rows)
        lower,choices,states=minimum(n,actions)
        upper=0 if header is None else len(panels[header])
        check(lower==upper,'open price gap')
        data.append(dict(maximum=b,upper_library=header or '-',witnesses=n,
                         directions=num,actions=len(actions),maximal=choices,states=states,
                         minimum=lower or 'impossible'))
    save(dest/'s38-sites-prices.tsv',data)
    save(dest/'s38-sites-price-inputs.tsv',cases)
    print('Four-site price library bounds',[(r['maximum'],r['minimum'])for r in data])


def main(dest,tool):
    bank={w:(front,dict(failed))for w,_,_,_,_,_,_,front,failed in decode(tool)if failed}
    verify(bank,dest)


if __name__=='__main__':main(Path(sys.argv[1]),sys.argv[2])
