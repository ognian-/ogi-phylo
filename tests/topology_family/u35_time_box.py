"""Count temporal offers over the complete registered box.

An alignment is one bit. Simultaneously relabeling the seed and both
donors permutes the alignments bijectively and preserves every charge.
The lexicographic first witness still uses the separate literal loop.
"""
from argparse import ArgumentParser
from itertools import permutations, combinations
from math import comb
from pathlib import Path
import numpy as np
from campaign import table
from optimal import check
from u29_region import pair,productions
from u30_run import rows
from u35_census import Panel


def orbits(panel):
    def relabel(t):
        if len(t)==1:
            return (1<<p[t[0].bit_length()-1],)
        return pair(relabel(t[1]),relabel(t[2]))
    action=[]
    for p in permutations(range(panel.n)):
        action.append([panel.id[relabel(t)] for t in panel.full])
    size=len(panel.full)
    seen=bytearray(size**3)
    for b in range(size):
        for x,y in combinations((j for j in range(size) if j!=b),2):
            key=(b*size+x)*size+y
            if seen[key]:
                continue
            orbit={(a[b]*size+min(a[x],a[y]))*size+max(a[x],a[y]) for a in action}
            check(min(orbit)==key,"noncanonical triple")
            for i in orbit:
                seen[i]=1
            yield b,x,y,len(orbit)
    check(sum(seen)==size*comb(size-1,2),"missing orbit")


def bits(x):
    return int.from_bytes(np.packbits(x,bitorder="little").tobytes(),"little")


def run(folder):
    first={(int(z["n"]),int(z["width"])):z for z in rows(folder/"u35-time-census.tsv")}
    results=[]
    for n in (3,4,5):
        panel=Panel(n)
        size=len(panel.full)
        ids={}
        req=[sum(1<<ids.setdefault(k,len(ids)) for k in productions(t)) for t in panel.full]
        matrices=[panel.inputs(j)[1] for j in range(1,5)]
        prices=np.ascontiguousarray(np.concatenate(matrices).T)
        optimum=prices.min(axis=0)
        sub=[bits(a>optimum) for a in prices]
        lower=[[bits(a<b) for b in prices] for a in prices]
        # Separate counters per width. One integer encodes all alignments.
        totals=[[0,0] for _ in matrices]
        sizes=[len(m) for m in matrices]
        masks=[(1<<s)-1 for s in sizes]
        classes=paid=eligible=all_pairs=0
        for b,x,y,copies in orbits(panel):
            all_pairs+=copies
            classes+=1
            active=req[b]|req[x]|req[y]
            px,py=active&~(req[b]|req[x]),active&~(req[b]|req[y])
            slots=px.bit_count()
            if slots==0 or slots!=py.bit_count():
                continue
            paid+=1
            eligible+=copies
            missing=[m&~active for m in req]
            names=[i for i,m in enumerate(missing) if not m]
            for donor in names:
                lo,hi=sorted((p&req[donor]).bit_count() for p in (px,py))
                if lo==hi:
                    continue
                chosen=sub[donor]
                for t in names:
                    chosen &= ~lower[t][donor]
                if not chosen:
                    continue
                # A useful improving name using a strict subset of the
                # request survives the omission of at least one new rule.
                # Conversely each such surviving name uses a strict subset.
                better={}
                for j,m in enumerate(missing):
                    if m and m.bit_count()<=hi:
                        better[m]=better.get(m,0)|lower[j][donor]
                for request in missing:
                    if not lo<request.bit_count()<=hi:
                        continue
                    good=chosen&better[request]
                    if good:
                        for m,v in better.items():
                            if m!=request and m&request==m:
                                good &= ~v
                    alive=chosen
                    for k,width in enumerate(sizes):
                        totals[k][0]+=copies*(alive&masks[k]).bit_count()
                        totals[k][1]+=copies*(good&masks[k]).bit_count()
                        alive>>=width
                        good>>=width
        check(all_pairs==size*comb(size-1,2),"pair count")
        for w,(x,y) in enumerate(totals,1):
            values=n,w,sizes[w-1],all_pairs,eligible,x,y
            if (n,w) in first:
                check(tuple(map(int,first[n,w].values()))==values,"literal count disagreed")
            results.append((*values,classes,paid))
            print(*results[-1],flush=True)
    table(folder/"u35-time-box.tsv","n width alignments donor_pairs equal_paid offers successful orbits eligible_orbits",results)


if __name__=="__main__":
    p=ArgumentParser(description=__doc__)
    p.add_argument("folder",type=Path)
    run(p.parse_args().folder)
