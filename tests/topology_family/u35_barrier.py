"""Exploratory SPR obstruction census, independent of all scheduling and tie seeds."""
from argparse import ArgumentParser
from collections import Counter
from itertools import combinations_with_replacement, permutations
from math import comb, factorial, prod
from pathlib import Path
import numpy as np
from campaign import table
from optimal import check
from u29_oracle import catalogue
from u29_region import encode
from u31_spr import regrafts
from u32_check import move_set
from u35_census import score, alignment, text


def arrangements(n,w):
    # A sorted tuple of binary rows quotients the named permutations.
    # Retain exactly one column ordering. Recover the exact number of
    # distinct labelled multisets by the size of its stabilizer.
    maps=[[sum((a>>j&1)<<i for i,j in enumerate(perm)) for a in range(1<<w)]
          for perm in permutations(range(w))]
    for words in combinations_with_replacement(range(1<<w),n):
        cols=tuple(sum((v>>j&1)<<i for i,v in enumerate(words)) for j in range(w))
        if not all(2<=m.bit_count()<n for m in cols):
            continue
        stabilizer=0
        for perm in maps:
            code=tuple(sorted(perm[v] for v in words))
            if code<words:
                break
            stabilizer+=code==words
        else:
            def den(items):
                return prod(factorial(k) for k in Counter(items).values())
            copies,rem=divmod(factorial(n)*den(cols),stabilizer*den(words))
            check(copies and not rem,"stabilizer")
            yield tuple(sorted(cols)),copies


def traps(prices,neighbors,rings):
    best=prices.min()
    points=np.flatnonzero((prices>best)&(prices[neighbors].min(axis=1)>=prices))
    todo=set(map(int,points))
    while todo:
        seed=min(todo)
        group={seed}
        queue=[seed]
        ok=True
        for x in queue:
            for y in rings[x]:
                if prices[y]==prices[x] and y not in group:
                    if y not in todo:
                        ok=False
                    else:
                        group.add(y)
                        queue.append(y)
        todo-=group
        if ok:
            yield int(prices[seed]),group


def run(dest,maximum):
    census,first=[],[]
    for n in range(3,maximum+1):
        trees=list(sorted(catalogue(n)))
        names={v:j for j,v in enumerate(trees)}
        rings=[{names[x] for x in regrafts(t)} for t in trees]
        check(all(j in rings[y] for j,r in enumerate(rings) for y in r),"directed SPR")
        d=max(map(len,rings))
        neighbors=np.array([sorted(r)+[j]*(d-len(r)) for j,r in enumerate(rings)],dtype=np.int32)
        values=np.array([[score(t,m) for t in trees] for m in range(1<<n)],dtype=np.int16)
        for w in range(1,6 if n<=6 else 5):
            alignments=tests=affected=components=tied=unique=0
            samples={}
            for cols,copies in arrangements(n,w):
                tests+=1
                alignments+=copies
                prices=values[list(cols)].sum(axis=0,dtype=np.int16)
                best=int(prices.min())
                count=int((prices==best).sum())
                for cost,group in traps(prices,neighbors,rings):
                    components+=copies
                    affected+=copies*len(group)
                    multi=len(group)>1
                    good=multi and cost==best+1 and count==1
                    tied+=copies*len(group)*multi
                    unique+=copies*len(group)*good
                    for k,ok in (("blocked",True),("multi",multi),("unique",good)):
                        if ok and k not in samples:
                            seed=min(group)
                            check(all({names[y] for y in move_set(trees[j])}==rings[j]
                                      and all(prices[y]>cost for y in rings[j]-group) for j in group),
                                  "incorrect component")
                            samples[k]=(k,n,w,text(cols),"A"*w,",".join(alignment(n,cols)),
                                        encode(trees[seed]),cost,best,count,len(group),
                                        encode(trees[int(np.argmin(prices))]))
            check(alignments==comb((1<<n)-n-2+w-1,w),"incomplete orbit weights")
            census.append((n,w,tests,alignments,len(trees),alignments*len(trees),components,affected,tied,unique))
            first.extend(samples.values())
            print(*census[-1],flush=True)
    table(dest/"u35-spr.tsv","n width orbits alignments starts cases components trapped multi unique",census)
    table(dest/"u35-spr-examples.tsv","type n width masks ua tips start price best winners component winner",first)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("dest",type=Path)
    p.add_argument("--max-tips",type=int,default=7)
    a=p.parse_args()
    run(a.dest,a.max_tips)
