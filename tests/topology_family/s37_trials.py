"""Compare exterior-constrained profiles with unpruned names and signed prices."""
from collections import Counter
from hashlib import sha256
from pathlib import Path
from random import Random
import sys
from optimal import brute,check
from s31_guard import fixtures
from s32_core_check import replay
from s32_intersect import Limit
from s32_intersect_check import align
from s33_audit import exhaustive
from s34_excess import LocalFilter
from s35_positive_trials import junction,spectrum,verify_tree
from s32_separator_cases import data
from s34_separator_oracle import Signed
from s36_orbit import Excess as Prior
from s36_orbit_trials import control
from s37_wide import Excess,Wide
from t29_live_open import save

FIELDS='joins bounds early stems passes envelopes reduced_masks classes largest banned multiple productions coefficients'


def fields(m):
    return {f:m[f]for f in FIELDS.split()}


def local(dest):
    rows=[]
    for case in ('basic','wrapped','ban'):
        for k in range(5 if case=='ban'else 4,10):
            for mode in range(6 if case=='ban' else 4):
                cell,cols=control(k,mode) if case=='ban' else junction(k,mode,case=='wrapped')
                n=len(cols[0])-1
                old=Counter()
                prior,names=spectrum(LocalFilter(n,cell,cols,old,1_000_000,10),k<=6)
                check(cell.count==sum(prior.values()),'prior mass')
                weights={c:j+1 for j,c in enumerate(cols)}
                def price(v):
                    return sum(x*weights[c] for x,c in zip(v,cols,strict=True))
                lo=min(map(price,prior))
                hi=max(map(price,prior))
                for cap in sorted({lo-1,lo,(lo+hi)//2,hi}):
                    result={z:v for z,v in prior.items() if price(z)<=cap}
                    picked={t:z for t,z in names.items() if price(z)<=cap}
                    meter=Counter()
                    g=Wide(n,cell,cols,meter,1_000_000,force=True,ceiling=cap,weights=weights)
                    reduced,actual=spectrum(g,k<=6)
                    check(reduced==result and actual==picked,'exterior pruning changed physical names')
                    for t,z in actual.items():
                        check(tuple(replay(c[0],c[1:],t) for c in cols)==z and cell.required<=set(t)
                              and not cell.bans.intersection(t),'violation or wrong price')
                    rows.append(dict(case=case,k=k,mode=mode,n=n,cap=cap,lo=lo,hi=hi,vectors=len(result),
                        volume=cell.count,count=sum(result.values()),physical=len(actual),old=old['joins'],
                        **fields(meter),stamp=sha256(repr(sorted(result.items())).encode()).hexdigest()))
    save(dest/'s37-local.tsv',rows)
    rows=[]
    for j,(tag,n,cols) in enumerate(fixtures()):
        ua,*tips=align(cols)
        f=Excess(ua,tips,force=True)
        reference=Prior(ua,tips,force=True)
        score,names=brute(ua,tips)
        check(score==reference.score==f.score and f.allocations==reference.allocations,'wrong global price')
        rows.append(dict(index=j,tag=tag,n=n,score=score,trees=len(names),
                   **fields(f.meter),names=exhaustive(f,names)))
    save(dest/'s37-small.tsv',rows)


def wide(dest):
    rows=[]
    for n,k in [(16,3),(64,5),(64,6),(64,7),(128,7),(1024,7),(64,8),(64,9),(64,10),
                (64,11),(64,12),(64,13),(128,12),(128,13)]:
        ua,*tips=data([0]*k,copies=k+1,extras=[(0,"A")]*(n-2-3*k)+
                      [(i,"C")for i in range(1,k+1)])
        signed=Signed([ua,*tips],0)
        score=signed.score
        count,control=signed.calculate(cap=2_000_000)
        prices=[]
        arms=['bound']
        if n==64 and k in (5,6,7):
            arms=['previous','stem',*arms]
        for arm in arms:
            probes=[]
            meter=Counter()
            try:
                opts={} if arm=='previous' else {'early':arm=='bound'}
                f=(Prior if arm=='previous' else Excess)(ua,tips,exceptions=k+1,**opts)
                check((score,count)==(f.score,f.count),'incorrect wide family')
                rng=Random(f'S37/{k}/{n}')
                for i in [0,count//2,count-1,*[rng.randrange(count)for _ in range(17)]]:
                    v=f.unrank(i)
                    check(f.rank(v)==i and verify_tree(ua,tips,v)==score,'bad sampled rank')
                    probes.append(sha256(str(v).encode()).hexdigest())
                meter=f.meter
                status='priced'
                if arm!='previous':
                    prices.append(probes)
                del f
            except Limit as why:
                check(k>=12 or arm=='previous' and k==7,'unexpected limit')
                status=str(why)
            if (n,k,arm)==(64,7,'previous'):
                check(status=='excess profile budget','missing refusal')
            rows.append(dict(n=n,k=k,arm=arm,degree=n-2*k,score=score,reference=count,control=control,status=status,
                    samples=len(probes),**fields(meter),stamp=sha256(''.join(probes).encode()).hexdigest()))
            print(n,k,arm,status,meter['joins'],meter['bounds'],flush=True)
            save(dest/'s37-markers.tsv',rows)
        check(not prices or all(p==prices[0]for p in prices),'different names in stem control')


if __name__=='__main__':
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    for fn in sys.argv[2:] or ['local','wide']:
        {'local':local,'wide':wide}[fn](dest)
