"""Independent orbit count for one refill. Vectorize over every named alignment."""
from functools import cache
from pathlib import Path
import sys
import numpy as np
from campaign import table
from optimal import check
from u29_region import productions
from u35_census import Panel
from u35_time_box import orbits


def run(out):
    stats=[]
    for n in (3,4,5):
        p=Panel(n)
        ids={}
        req=[sum(1<<ids.setdefault(k,len(ids)) for k in productions(t)) for t in p.full]
        changes=list(orbits(p))
        @cache
        def options(g):
            missing=tuple(v&~g for v in req)
            # Collapse duplicate requests and count each available name once.
            return [(v.bit_count(),[j for j,u in enumerate(missing) if not u&~v])
                    for v in sorted(set(missing))]
        for w in range(1,5):
            _,prices,_=p.inputs(w)
            total=unique=reversed_=pure=0
            @cache
            def values(g):
                bank=np.full((n,len(prices)),30000,dtype=np.int16)
                for slots,names in options(g):
                    costs=prices[:,names]
                    best=costs.min(axis=1)
                    code=(best+1)*128-(costs==best[:,None]).sum(axis=1)
                    np.minimum(bank[slots],code,out=bank[slots],casting='unsafe')
                return np.minimum.accumulate(bank,axis=0)
            for b,x,y,m in changes:
                a=values(req[b]|req[x])
                c=values(req[b]|req[y])
                total+=m*len(prices)*(n-1)
                unique+=m*int((a[0]!=c[0]).sum())*(n-1)
                equal=a[1:]//128==c[1:]//128
                reverse=equal&(((a[0]<c[0])&(a[1:]>c[1:]))|((a[0]>c[0])&(a[1:]<c[1:])))
                reversed_+=m*int(reverse.sum())
                pure+=m*int((reverse&(a[0]//128==c[0]//128)&(a[0]//128==a[1:]//128)).sum())
            stats.append((n,w,len(changes),total,unique,reversed_,pure))
            print(*stats[-1],flush=True)
            values.cache_clear()
            if pure:
                break
        if pure:
            break
    check(pure>0,'no reversal')
    table(out/'files-audit.tsv','n width orbits files unique reverse same_price',stats)


if __name__=='__main__':
    run(Path(sys.argv[1]))
