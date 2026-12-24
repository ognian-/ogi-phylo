"""Small independent controls for charged joins and delayed integer moment envelopes."""
from collections import Counter
from itertools import product
from random import Random
from types import SimpleNamespace

from a19_repack import check
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a27_literal import excess
from a28_cut_round import scheme, UNIT
from a28_tail import Budget
from a31_grid import span, validate, compatible, join_price
from a32_moment import bound, SCALES
from a32_boxes import joined
from b21_distance_literal import trees, clades


def projections():
    rng = Random(320031)
    named = trees(range(5))
    cuts = [clades(t)[1]-{31} for t in named]
    a,b = (0,1,2),(1,2,3)
    stats = Counter()
    example = None
    for j in range(768):
        values = [(0,)*4] + [tuple(rng.randrange(2) for _ in range(4)) for i in range(5)]
        cols = tuple(zip(*values,strict=True))
        ref = SimpleNamespace(floor={i:len(set(c))-1 for i,c in enumerate(cols)},
                              values=lambda group:list(zip(*(cols[i] for i in group),strict=True)))
        bank = SimpleNamespace(proof=ref)
        prices = {t:tuple(excess(t,c) for c in cols) for t in named}
        hits = {}
        for group in (a,b):
            result = span(bank,group)
            validate(bank,group,result)
            target = len(set(ref.values(group)))-1-sum(ref.floor[i] for i in group)
            actual = {(t,tuple(p[i] for i in group)) for t,p in prices.items()
                      if sum(p[i] for i in group)==target}
            choices = {(t,z) for t,c in zip(named,cuts,strict=True)
                       for z,options in result[-1].items() if any(u<=c for u in options)}
            check(actual==choices,'incorrect charged triple')
            hits[group] = result
        domain = SimpleNamespace(need=frozenset(),ban=frozenset())
        if j%2:
            domain.need = frozenset([rng.choice(sorted(rng.choice(cuts)))])
        masks = {t:c for t,c in zip(named,cuts,strict=True) if domain.need<=c}
        l,r = (hits[g][2] for g in (a,b))
        retained = set()
        for u,v in product(l,r):
            if u[1:]!=v[:2]:
                stats['unequal'] += 1
                continue
            left = [o for o in l[u] if compatible(domain.need,o)]
            right = [o for o in r[v] if compatible(domain.need,o)]
            if not left or not right:
                continue
            z = (*u,v[-1])
            joined = [(x,y) for x,y in product(left,right) if compatible(x,y)]
            actual = {t for t in masks if prices[t]==z}
            claimed = {t for t,c in masks.items() if any(x|y<=c for x,y in joined)}
            check(actual==claimed,'failed shared projection')
            if joined:
                stats['matched'] += 1
                retained |= actual
                continue
            stats['conflict'] += 1
            lifted = join_price({a:left,b:right},hits.__getitem__,domain,dict(enumerate(z)))
            if lifted[-1]!='-':
                stats['lifted'] += 1
                w = parse_terms(lifted[-3])
                check(all(sum(prices[t][i]*k for i,k in w.items())>=lifted[-2] for t in masks),
                      'invalid conditional projection price')
                if example is None or domain.need==frozenset() and example[1]:
                    example = values,domain.need,z,lifted
        exact = {t for t in masks if prices[t][:3] in l and prices[t][1:] in r}
        check(exact==retained,'lost tight topology')
    check(stats['matched'] and stats['conflict'] and stats['unequal'] and stats['lifted'],'vacuous join')
    print('Five named tips, 768 charged alignments',dict(stats),'example',example)


def moments():
    rng = Random(320032)
    support = [frozenset(clades(t)[1]-{63}) for t in trees(range(6))]
    stats = Counter()
    for trial in range(96):
        sample = rng.choice(support)
        need = frozenset(rng.sample(sorted(sample),trial%4))
        eligible = [t for t in support if need<=t]
        pool = sorted(set.union(*(set(c) for c in eligible))-need)
        raw = {x:rng.randrange(1,3*UNIT) for x in rng.sample(pool,min(25,len(pool)))}
        def score(t,fee):
            return sum(fee.get(x,0) for x in t)
        floor = score(sample,raw)
        admissible = [t for t in eligible if score(t,raw)>=floor]
        f = Factors(6,need,frozenset())
        readings = []
        for scale in SCALES:
            h,loss,upper = bound(f,(floor,raw),scale)
            _,goal,w,d = scheme(f,(floor,raw),scale,Budget())
            expected = min(len(eligible),sum(1<<score(t,w) for t in eligible)>>h)
            check(len(admissible)<=upper==expected and (h,loss)==(goal,d)
                  and all(score(t,w)>=h for t in admissible),'wrong moment or lost eligible tree')
            readings.append(upper)
        stats['tightened'] += min(readings)<len(eligible)
        stats['extra'] += min(readings)<min(readings[:3])
    # A rare displayed cherry has small weight. Scales above eight recover
    # a substantially better bound than rounding that weight to a single bit.
    cherry = (UNIT//6,{3:UNIT//6})
    f = Factors(6,frozenset(),frozenset())
    control = [bound(f,cherry,s)[2] for s in SCALES]
    check(stats['tightened'] and min(control)<min(control[:3]),'vacuous moments')
    print('Six named tips, 96 signed hierarchies',dict(stats))


def cuts():
    rng = Random(320033)
    nontrivial = 0
    for _ in range(128):
        rows = {0:rng.randrange(8),1:rng.randrange(8)}
        cols = {k:rng.randrange(6) for k in range(3)}
        costs = {(a,b):rng.randrange(4) for a in rows for b in cols}
        edges = sorted(costs)
        best = 0
        for x in product(*(range(costs[e]+1) for e in edges)):
            if (max(sum(x[3*i:3*i+3])-rows[i] for i in rows)<=0
                and all(x[j]+x[j+3]<=cols[j] for j in cols)):
                best = max(best,sum(x))
        value,side = joined(rows,cols,costs)
        check(value==best,'incorrect cut')
        nontrivial += value<min(sum(rows.values()),sum(cols.values()),sum(costs.values()))
    check(nontrivial,'vacuous cut check')
    print('128 small integer tables checked by enumeration, strict',nontrivial)


if __name__=='__main__':
    projections()
    moments()
    cuts()
