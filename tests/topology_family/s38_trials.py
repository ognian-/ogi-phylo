"""Capped deleted-site search and series checks on physical names."""
from collections import Counter
from hashlib import sha256
from itertools import product
from pathlib import Path
from random import Random
from unittest.mock import patch
import sys
import s37_trials as old
from optimal import check
from s32_core_check import replay
from s32_intersect import Limit
from s32_separator_cases import data
from s33_excess import layers as brute
from s33_separator_oracle import anatomy,signed
from s34_separator_oracle import Signed
from s38_wide import Excess,Wide,layers
from t29_live_open import save

FIELDS='admitted blocked peak subsets joins bounds early stems passes envelopes reduced_masks classes largest banned multiple productions stored integer_products coefficients'


def fields(m):
    return {f:m[f]for f in FIELDS.split()}


def local(dest):
    def renamed(path,rows):
        save(dest/path.name.replace('s37-','s38-'),rows)
    with patch.multiple(old,Excess=Excess,Wide=Wide,save=renamed,fields=fields):
        old.local(dest)


def order(dest):
    records=[]
    rng=Random(3831)
    for k in range(13):
        samples=product(range(1,4),repeat=k) if k<=6 else [
            tuple(rng.randrange(1,21)for _ in range(k))for _ in range(6)]
        trials=visits=bounded=omitted=0
        for w in samples:
            results=list(brute(w))
            trials+=1
            visits+=len(results)
            check(list(layers(w,lambda:None,Counter(),100000))==results,'wrong tie order')
            cap=sum(w)//3
            partial=list(layers(w,lambda:cap,Counter(),100000))
            check(partial==[a for a in results if a[0]<=cap],'bad weight cutoff')
            bounded+=len(partial)
            omitted+=len(results)-len(partial)
        records.append(dict(columns=k,trials=trials,full=visits,within=bounded,omitted=omitted))
    w=(1,)+(200,)*127
    check(list(layers(w,lambda:199,Counter(),2))==[(0,()),(1,(0,))],'very heavy sites')
    records.append(dict(columns=128,trials=1,full=2**128,within=2,omitted=2**128-2))
    save(dest/'s38-layers.tsv',records)


def marker(n,k):
    return data([0]*k,copies=k+1,extras=[(0,'A')]*(n-2-3*k)+[(i,'C')for i in range(1,k+1)])


def controls(dest):
    ua,*tips=marker(64,12)
    rows=[]
    for arm,request,match in (
        ('patterns',lambda:old.Excess(ua,tips,exceptions=13),'excess subset limit'),
        ('deletions',lambda:Excess(ua,tips,deletions=1),'weighted deletion budget'),
        ('joins',lambda:Excess(ua,tips,budget=150),'excess profile budget'),
        ('degree',lambda:Excess(ua,tips,exceptions=12),None),
        ('signed',lambda:Signed([ua,*tips],0).calculate(cap=10),'signed assignment limit')):
        try:
            request()
        except (Limit,ValueError) as why:
            check(match is None and isinstance(why,Limit) or str(why)==match,'wrong refusal')
            rows.append(dict(arm=arm,reason=str(why),returned=0))
        else:
            raise AssertionError('missing refusal '+arm)
    save(dest/'s38-refusals.tsv',rows)


def wide(dest):
    rows=[]
    for n,k in [(64,5),(64,7),(64,11),(64,12),(64,13),(128,12),(128,13),
                (64,14),(64,16),(128,20),(128,24),(128,32),(1024,13)]:
        ua,*tips=marker(n,k)
        shape=anatomy([ua,*tips],0)
        count,support=signed(shape)
        score=shape[-1]
        check(all(z==count for z in support.values()),'missing compulsory mark')
        work=0
        if n<1024 and k<=13:
            direct=Signed([ua,*tips],0)
            reference,work=direct.calculate(cap=2_000_000)
            check((direct.score,reference)==(score,count),'two signed prices')
        arms=['series']
        if n==64 and k in (12,13):arms.append('lazy')
        for arm in arms:
            probes=[]
            f=Excess.__new__(Excess)
            try:
                f.__init__(ua,tips,exceptions=k+1,series=arm=='series')
                check((score,count)==(f.score,f.count) and len(f.ledger)==2,'global price')
                rng=Random(f'S38/{k}/{n}')
                for i in [0,count//2,count-1,*[rng.randrange(count)for _ in range(17)]]:
                    v=f.unrank(i)
                    pay=sum(m*replay(c[0],c[1:],v) for c,m in zip(f.columns,f.weights,strict=True))
                    check(f.rank(v)==i and pay==score,'bad sampled rank')
                    probes.append(sha256(str(v).encode()).hexdigest())
                for i in (-1,count):
                    try:f.unrank(i)
                    except ValueError:continue
                    raise AssertionError('accepted invalid rank')
                status='priced'
            except Limit as why:
                check(arm=='lazy','unexpected series refusal')
                status=str(why)
            m=f.meter
            rows.append(dict(n=n,k=k,arm=arm,patterns=len(f.columns),layer_space=1<<len(f.columns),
                        degree=n-2*k,score=score,reference=count,control=work,status=status,
                        samples=len(probes),**fields(m),stamp=sha256(''.join(probes).encode()).hexdigest()))
            print(n,k,arm,status,m['joins'],m['productions'],m['integer_products'],flush=True)
            save(dest/'s38-markers.tsv',rows)
            del f


if __name__=='__main__':
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    for name in sys.argv[2:]or ['order','controls','local','wide']:
        {'order':order,'controls':controls,'wide':wide,'local':local}[name](dest)
