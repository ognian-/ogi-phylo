"""Literal junction checks and wide signed marker counts for exchangeable exceptions."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from random import Random
import sys
from optimal import check
from s32_intersect import Limit
from s32_core_check import replay
from s33_positive import Cell
from s34_excess import LocalFilter
from s35_positive_trials import junction,spectrum,ordered,verify_tree
from s35_positive import Excess as Earlier
from s36_orbit import Wide,Excess
from t29_live_open import save

FIELDS = 'joins reduced_masks labeled_subsets classes largest banned multiple productions coefficients'


def control(k,mode):
    # Three G tips, pair bans include independent twins, a clique,
    # an almost-clique and a transposition blocked only by the exterior.
    ua = 1<<k
    pairs = [(),((1,2),(2,4),(1,4)),((1,4),(2,4)),((1,4),(2,4),(1,ua)),
             ((1,ua),(2,ua)),((1,2),(2,4),(4,8))]
    return Cell(ua,frozenset({ua-1}),frozenset(pairs[mode])),['AGGG'+'A'*(k-3),'TGGT'+'A'*(k-3)]


def local(dest):
    rows = []
    for case in ('basic','wrapped','ban'):
        for k in range(5 if case=='ban' else 4,10):
            for mode in range(6 if case=='ban' else 4):
                cell,cols = control(k,mode) if case=='ban' else junction(k,mode,case=='wrapped')
                n = len(cols[0])-1
                check(cell.count,'no completions')
                old,meter = Counter(),Counter()
                prior,names = spectrum(LocalFilter(n,cell,cols,old,1_000_000,10),k<=6)
                result,actual = spectrum(Wide(n,cell,cols,meter,1_000_000,force=True),k<=6)
                check(result==prior and actual==names and sum(result.values())==cell.count,'local family')
                for t,value in names.items():
                    check(tuple(replay(c[0],c[1:],t)for c in cols)==value,'literal costs')
                    check(cell.required<=set(t) and not cell.bans.intersection(t),'pair ignored')
                rows.append(dict(case=case,k=k,mode=mode,n=n,score_vectors=len(result),count=cell.count,
                            physical=len(actual),old=old['joins'],**{f:meter[f] for f in FIELDS.split()},
                            stamp=sha256(repr(sorted(result.items())).encode()).hexdigest()))
    save(dest/'s36-local.tsv',rows)


def wide(dest):
    rows = []
    for n,k in [(16,3),(32,4),(32,5),(64,5),(128,5),(1024,5),(64,6),(128,6),(64,7)]:
        ua,tips,score,count = ordered(k,n)
        try:
            prev = Earlier(ua,tips,exceptions=k+1)
            check((prev.score,prev.count)==(score,count),'incorrect earlier population')
            old = prev.meter['joins']
        except Limit as why:
            old = str(why)
        probes = []
        meter = Counter()
        try:
            g = Excess(ua,tips,exceptions=k+1)
            check((score,count)==(g.score,g.count),'wrong wide population')
            rng = Random(f'S36/{k}/{n}')
            for i in [0,count//2,count-1,*[rng.randrange(count)for _ in range(17)]]:
                t = g.unrank(i)
                check(g.rank(t)==i and verify_tree(ua,tips,t)==score,'bad sampled rank')
                probes.append(sha256(str(t).encode()).hexdigest())
            meter = g.meter
            status = 'priced'
        except Limit as why:
            check(k==7,'unexpected refusal')
            status = str(why)
        if (n,k)==(64,5):
            check(old=='excess profile budget' and meter['exceptional']==6 and
                  meter['peak_degree']==54 and meter['joins']<1_000_000,'missing reference case')
        rows.append(dict(n=n,k=k,degree=n-2*k,score=score,reference=count,status=status,
                    old=old,samples=len(probes),**{f:meter[f] for f in FIELDS.split()},
                    stamp=sha256(''.join(probes).encode()).hexdigest()))
        print(n,k,old,status,meter['joins'],flush=True)
    save(dest/'s36-markers.tsv',rows)


if __name__=='__main__':
    dst = Path(sys.argv[1])
    dst.mkdir(exist_ok=True,parents=True)
    local(dst)
    wide(dst)
