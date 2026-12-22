"""Joint binary thresholds on sites 2205 and 807, sharing each named split."""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from itertools import product
from math import comb, prod
from pathlib import Path

from a21_marked import ROOT, SITES, cases, check, f, pinned, table


def paired(lower,upper,stem,reroot=True):
    # A distinguished terminal fixes the left child of every unordered split.
    # Grouping identical mask pairs keeps the topology shared across sites.
    @cache
    def dist(tips):
        if len(tips)==1:
            (x,y,n),=tips
            return ((x,y,0,0,f(n)),)
        counts=Counter()
        original=tuple(n for x,y,n in tips)
        limits=[range(n+1) for n in original]
        limits[0]=range(1,original[0]+1)
        for sizes in product(*limits):
            if sizes==original:
                continue
            left=tuple((x,y,c) for (x,y,n),c in zip(tips,sizes) if c)
            right=tuple((x,y,n-c) for (x,y,n),c in zip(tips,sizes) if n>c)
            mult=prod(comb(n-int(i==0),c-int(i==0)) for i,(n,c) in enumerate(zip(original,sizes)))
            for x,y,a,b,p in dist(left):
                q=mult*p
                for u,v,c,d,r in dist(right):
                    e=a+c+int(not x&u)
                    if e>4:
                        continue
                    h=b+d+int(not y&v)
                    if h<=4:
                        counts[x&u or x|u,y&v or y|v,e,h] += q*r
        return tuple((*key,val) for key,val in counts.items())

    def evaluate(tips):
        return dist(tuple(sorted((x,y,n) for (x,y),n in Counter(tips).items())))

    out=Counter()
    if reroot:
        # Join the two messages on the required edge. The exterior
        # stem is an ordinary labelled terminal on its side of this edge.
        for x,y,a,b,p in evaluate(lower):
            for u,v,c,d,r in evaluate((*upper,stem)):
                i=a+c+int(not x&u)
                j=b+d+int(not y&v)
                if i<=4 and j<=4:
                    out[i,j]+=p*r
        return out
    # Alternative computation via the stem, with a special transferred
    # pair of masks for the complete inner subtree.
    for x,y,a,b,p in evaluate(lower):
        for u,v,c,d,r in evaluate((*upper,(x,y))):
            i=a+c+int(not u&stem[0])
            j=b+d+int(not v&stem[1])
            if i<=4 and j<=4:
                out[i,j] += p*r
    return out


def inputs(data):
    unique = {}
    base = pinned(data)
    for b,c,name,parts,edges,bans,queries in cases(data,base):
        inner,outer = sorted(parts)
        tips = tuple(zip(*(queries[i] for i in SITES[:2]),strict=True))
        lower = tuple(v for i,v in enumerate(tips[:-1]) if inner>>i&1)
        upper = tuple(v for i,v in enumerate(tips[:-1]) if not inner>>i&1)
        case = (lower,upper,tips[-1])
        check(unique.setdefault(b,case)==case,'pair differs between classes')
    check(sorted(unique)==[125,126],'missing joint input')
    return unique


def run(output,data,replay):
    output.mkdir(parents=True,exist_ok=True)
    records = []
    for box,case in inputs(data).items():
        result = paired(*case)
        check(result and all(2<=i<=4 and 2<=j<=4 for i,j in result),'inconsistent pair')
        if replay:
            check(result==paired(*case,reroot=False),'root placement altered joint counts')
        records.extend((box,i,j,result[i,j]) for i in (2,3,4) for j in (2,3,4))
        print('joint scores',box,sum(result.values()),flush=True)
    table(output/'d6-pair.tsv','box score2205 score807 mass',records)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('output', type=Path)
    p.add_argument('--check-stem', action='store_true')
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    run(a.output,a.data,a.check_stem)
