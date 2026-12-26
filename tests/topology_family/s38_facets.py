"""Verify the finite price sets, including fractional and proper budgets."""
from collections import Counter,defaultdict
from itertools import product,permutations
from math import gcd
from pathlib import Path
import subprocess as sp
import sys
from optimal import check
from s38_floors import bits
from a38_vectors import decode,fits,string,vector
from t29_live_open import save
from u30_run import rows


def dot(p,x):
    return sum(a*b for a,b in zip(p,x,strict=True))


def small(k):
    # Enumerate edge subsets of all pairs and triples. A connected
    # subgraph with one fewer edge than vertices is a tree.
    n=2**k
    edges=[(i,i^(1<<j),j)for i in range(n)for j in range(k)if not i>>j&1]
    pool=[]
    for z in range(1,1<<len(edges)):
        seen=1
        left=list(bits(z))
        v=[0]*k
        for h in left:v[edges[h][2]]+=1
        for _ in left:
            for h in left:
                a,b,_=edges[h]
                if seen>>a&1 or seen>>b&1:seen|=(1<<a)|(1<<b)
        if seen.bit_count()==1+len(left):pool.append((seen,tuple(v)))
    for w in range(1,1<<n,2):
        if not all(any(t>>i&1 for t in bits(w))for i in range(k)):continue
        poss={v for a,v in pool if a&w==w}
        front=[q for q in poss if all(q==v or not fits(v,q)for v in poss)]
        yield w,sorted(front)


def smaller(out):
    result=[]
    fronts={1:{3:[(1,)]}}
    for k in (2,3):
        fronts[k]=dict(small(k))
        shapes=[(1,1)]if k==2 else [(0,1,1),(1,1,1),(1,1,2)]
        counts=Counter()
        for w,front in fronts[k].items():
            rates=[(p,min(dot(p,x)for x in front))for shape in shapes for p in sorted(set(permutations(shape)))]
            for x in product(range(1,1+(1<<(k-1))),repeat=k):
                if any(fits(q,x)for q in front):
                    counts['possible']+=1
                else:
                    p=next(p for p,rhs in rates if dot(p,x)<rhs)
                    counts[string(sorted(p))]+=1
        for key in ['possible',*map(string,shapes)]:
            result.append(dict(sites=k,supports=len(fronts[k]),first=key,cases=counts[key]))
    save(out/'s38-sites-proper.tsv',result)
    return fronts


def records(path):
    for line in path.read_text().splitlines():
        if line.startswith('facet '):
            k,w,a,b,c,d,rhs,*v=map(int,line.split()[1:])
            yield k,w,(a,b,c,d)[:k],rhs,tuple(vector(q)[:k]for q in v)


def rank(points):
    # With one intercept fixed, differences must span k-1 dimensions.
    base={}
    for x in points[1:]:
        r=[a-b for a,b in zip(points[0],x,strict=True)]
        for j in sorted(base):
            v=base[j]
            r=[v[j]*a-r[j]*b for a,b in zip(r,v,strict=True)]
        nonzero=[j for j,z in enumerate(r)if z]
        if nonzero:base[nonzero[0]]=r
    return len(base)


def emit(out,program,cube):
    fronts=smaller(out)
    fronts[4]={w:f for w,_,_,_,_,_,_,f,_ in decode(cube)}
    path=out/'s38-facets.raw'
    with path.open('w')as f:sp.run([program],check=True,stdout=f)
    used=Counter()
    first={}
    for k,w,p,rhs,chosen in records(path):
        good=fronts[k][w]
        check(min(p)>0 and gcd(*p)==1 and len(chosen)==k and rank(chosen)==k-1
              and all(q in good and dot(p,q)==rhs for q in chosen),'bad supporting price')
        key=k,p
        used[key]+=1
        if key in first:continue
        check(rhs==min(dot(p,q)for q in good),'wrong intercept')
        point=tuple(map(sum,zip(*chosen,strict=True)))
        # Every other primitive facet, including a proper projection,
        # has positive slack at the mean. Check all weights through four.
        for other in product(range(5),repeat=k):
            if other==p or gcd(*other)!=1:continue
            check(dot(other,point)>k*min(dot(other,q)for q in good),'shared price')
        first[key]=dict(sites=k,weights=string(p),support=w,rhs=rhs,
                        minimizers='|'.join(map(string,chosen)),numerators=string(point),denominator=k)
    counts=[]
    names='sites supports minimal facets constraints systems independent feasible vertices'.split()
    for line in path.read_text().splitlines():
        if not line.startswith('census '):continue
        r=dict(zip(names,map(int,line.split()[1:]),strict=True))
        k=r['sites']
        r['ordered']=sum(n==k for n,p in first)
        check(len(fronts[k])==r['supports'] and sum(map(len,fronts[k].values()))==r['minimal']and
              r['facets']==sum(amount for (n,p),amount in used.items()if n==k)and
              0<r['vertices']<=r['minimal'] and r['vertices']<=r['feasible']<=r['independent']<=r['systems'],
              'wrong count')
        counts.append(r)
    check([r['ordered']for r in counts]==[1,1,4,49],'price library')
    save(out/'s38-sites-vertices.tsv',counts)
    save(out/'s38-sites-facets.tsv',[dict(**first[key],occurrences=used[key])for key in sorted(first)])


def physical(raw):
    shapes=defaultdict(Counter)
    for k,w,p,rhs,chosen in records(raw/'symbolic/s38-facets.raw'):
        if k==4:shapes[w][string(sorted(p))]+=1
    result=[]
    for name in ('d2','d6','d10'):
        totals=Counter()
        selections=0
        for r in rows(raw/'scores'/f'{name}-binary.tsv'):
            w,m=int(r['support']),int(r['cases'])
            if w in shapes:
                selections+=m
                for p,n in shapes[w].items():totals[p]+=m*n
        for p,n in sorted(totals.items()):
            result.append(dict(case=name,shape=p,tests=n,all_tests=totals.total(),selections=selections))
    return result


if __name__=='__main__':emit(Path(sys.argv[1]),sys.argv[2],sys.argv[3])
