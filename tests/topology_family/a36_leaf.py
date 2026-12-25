"""Hold out other alignments for minority-conditioned regrafts.

Selections use only the alignment. All positions, including the edge
above the old root, are priced before looking at which prefixes won.
"""
from collections import Counter,defaultdict
from pathlib import Path
from random import Random
from unittest.mock import patch
import sys
import a35_leaf
from a19_repack import records,check
from a35_leaf import Moves
from u29_region import PUB
from u30_window import Source
from t29_live_open import save

CASES = ('d2','d6','d7','d9')
WIDTHS = (1,4,16,64)


def witnesses(case,data):
    r, = (r for r in records(PUB/'benchmark-founders.tsv') if r['case']==case)
    b = Source(data/r['source'],int(r['initial_TOTAL']))
    check(b.pin==r['source_sha256'],'founder pin')
    y, = (r for r in records(PUB/'R21-replay.tsv') if r['case']==case and r['panel']=='cold')
    path = data/'larch3-r21.e5SIe8JE/candidate/panels/validation/cold'/case/'solution/witness.pb'
    z = Source(path,int(y['tree']),b.identity)
    check(z.pin==y['witness_sha256'] and b.f.leaves==z.f.leaves,'solution pin')
    return {'founder':b,'witness':z}


def choose(base):
    """The two most balanced distinct fully binary splits, then two per minority tip."""
    n = len(base.f.leaves)-1
    pool = {}
    for i in range(base.width):
        shift = 4*(base.width-1-i)
        cats = Counter((x>>shift)&15 for x in base.f.leaves.values())
        if len(cats)!=2 or min(cats.values())<2 or any(x.bit_count()!=1 for x in cats):
            continue
        rare = min(cats,key=lambda x:(cats[x],x))
        tips = frozenset(t for t,x in base.f.leaves.items() if (x>>shift)&15==rare)
        # Complementary readings give the same split.
        split = min(tuple(sorted(tips)),tuple(sorted(base.f.leaves.keys()-tips)))
        pool.setdefault(split,(len(tips),i+1,tips))
    order = sorted(pool.values(),key=lambda z:(-z[0],z[1]))
    check(len(order)>=2,'no two distinct split columns')
    for j in range(n):
        carriers = [z for z in order if 1<<j in z[2]]
        minority = (carriers+[z for z in order if 1<<j not in z[2]])[:2]
        yield j,dict(fixed=order[:2],direct=minority)


def run(data,dest,case):
    dest.mkdir(exist_ok=True,parents=True)
    stats = defaultdict(Counter)
    details = []
    bases = witnesses(case,data)
    w = bases['founder'].width
    N = 2*len(bases['founder'].f.leaves)-5
    with patch.object(a35_leaf,'N',N):
        for j,policy in choose(bases['founder']):
            for label,base in bases.items():
                m = Moves(base,1<<j)
                rng = Random(f'A36/{case}/{label}/{j}')
                order = list(range(N))
                rng.shuffle(order)
                scatter = rng.choice([i for i in order if i!=m.native])
                shifts = {4*(w-i) for a in policy.values() for _,i,_ in a}
                costs = [m.price(i) for i in range(N)]
                changes = {h:[m.marginal(i,h) for i in range(N)] for h in shifts}
                check(costs[m.native]==base.score,'bad native')
                verify = {scatter,m.native,costs.index(min(costs))}
                for start,origin in (('native',m.native),('scatter',scatter)):
                    initial = costs[origin]
                    ids = [i for i in order if i!=origin]
                    fees = {}
                    oracle = min(costs)
                    for arm,sites in policy.items():
                        fees[arm] = [sum(changes[4*(w-k)][i] for _,k,_ in sites) for i in range(N)]
                        check(all(v<=costs[i]-m.reduced for i,v in enumerate(fees[arm])),'marginal sum')
                    for arm in ('fixed','direct','blind','refund'):
                        active = arm in fees
                        queue = sorted(ids,key=fees[arm].__getitem__) if active else ids
                        reads = 2*len(ids) if active else 0
                        refund = 2*len(ids)//w if arm=='refund' else 0
                        minority = sum(1<<j in z[2] for z in policy.get(arm,[]))
                        sites = ','.join(str(z[1]) for z in policy.get(arm,[])) or '-'
                        for limit in WIDTHS:
                            prefix = queue[:limit+refund]
                            win = min([origin,*prefix],key=costs.__getitem__)
                            verify.add(win)
                            gain = initial-costs[win]
                            blind = initial-min([initial]+[costs[i] for i in ids[:limit]])
                            paid = initial-min([initial]+[costs[i] for i in ids[:limit+2*len(ids)//w]])
                            row = dict(case=case,source=label,tip=j+1,width=w,start=start,
                                 origin=origin,initial=initial,native=base.score,oracle=oracle,arm=arm,
                                 sites=sites,minority=minority,limit=limit,prefix=len(prefix),winner=win,
                                 bill=2*(len(prefix)*w+reads),price=costs[win],gain=gain,blind=blind,refund=paid)
                            details.append(row)
                            for group in ('all',str(minority)) if active else ('all',):
                                stats[label,start,arm,group,limit].update(trials=1,gains=gain,blind=blind,
                                       paid=paid,wins=int(gain>paid),losses=int(gain<paid),
                                       optimal=int(costs[win]==oracle),bill=row['bill'],
                                       better_native=int(costs[win]<base.score))
                for i in sorted(verify):
                    check(m.verify(i)==costs[i],'unverified regraft')
    save(dest/f'{case}-leaves.tsv',details)
    save(dest/f'{case}-minority.tsv',[dict(case=case,source=b,start=s,arm=a,group=g,limit=l,**v)
             for (b,s,a,g,l),v in stats.items()])
    print(case,'tips',len(bases['founder'].f.leaves)-1,N,w,flush=True)


if __name__=='__main__':
    for c in sys.argv[3:] or CASES:
        run(Path(sys.argv[1]),Path(sys.argv[2]),c)
