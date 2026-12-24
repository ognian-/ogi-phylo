"""Exploratory high-mass extension. Round two prices only after combining them."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a19_repack import check,table,records
from a19_repack_rows import DEN,parse_terms
from a24_volume import Factors
from a27_modes_base import population
from a28_tail import Budget,Problem,Overflow,rounded,scalar

UNIT = 8*DEN
COUNT = 64
FIELDS = 'rank box piece path bank scale naive compatible status products slots naive_tail tail'


def scheme(f,cert,scale,budget):
    floor,load = cert
    simple,weights = rounded(cert,scale)
    # A realized display cannot spend the downward rounding loss on
    # crossing marks simultaneously. Relax all bans, keep required clades.
    groups = defaultdict(dict)
    for x,v in load.items():
        clade,y = f.locate(x)
        check(x not in f.need and y and y not in groups[clade],'unlicensed mark')
        groups[clade][y] = max(0,scale*v-UNIT*weights.get(x,0)),0
    loss = sum(Problem(len(f.parts[k]),m,budget).mx for k,m in groups.items())
    t = max(0,-(-(floor*scale-loss)//UNIT))
    check(t>=simple,'weakened threshold')
    return simple,t,weights,loss


def audit():
    from b21_distance_literal import clades,trees
    rng = Random(2857)
    tops = [clades(t)[1]-{63} for t in trees(range(6))]
    gain = 0
    for z in range(128):
        need = frozenset(rng.sample(sorted(rng.choice(tops)),z%4))
        eligible = [t for t in tops if t>=need]
        load = {x:rng.randrange(1,UNIT*3) for x in sorted(set.union(*eligible)-need)}
        scale = rng.randrange(1,8)
        f = Factors(6,need,frozenset())
        def value(t,w):
            return sum(w.get(x,0) for x in t)
        floor = value(rng.choice(eligible),load)
        simple,t,w,loss = scheme(f,(floor,load),scale,Budget())
        actual = max(sum(max(0,scale*v-UNIT*w.get(x,0)) for x,v in load.items() if x in top)
                     for top in eligible)
        check(loss==actual and all(value(top,w)>=t for top in eligible if value(top,load)>=floor),
              'false rounding loss')
        hits = [value(top,w) for top in eligible]
        check(Counter(h for h in hits if h>=t)==scalar(f,(t,w),Budget()),'spurious round-off tail')
        gain += t>simple
    check(gain,'no threshold gains')
    print('128 exact rounding controls on 945 trees,',gain,'strict thresholds')


def panel(src,proof):
    excluded = set()
    for path in ('d10-cuts-trials.tsv','first/d10-cuts-first.tsv','later/d10-cuts-later.tsv'):
        excluded.update(int(r['rank']) for r in records(src/path) if int(r['strict']))
    by_rank = {int(r['rank']):int(r['best']) for r in records(proof/'d10-price-limits.tsv')}
    check(len(by_rank)==2092,'unfinished pricing')
    return sorted((n for n,b in by_rank.items() if b and n not in excluded),
                  key=lambda n:(-by_rank[n],n))[:COUNT]


def run(src,proof,data,dest):
    ids = panel(src,proof)
    pool = population(data)
    certs = defaultdict(dict)
    for r in records(proof/'d10-coefficients.tsv'):
        n = int(r['rank'])
        if n in ids:
            key = int(r['box']),int(r['piece']),r['path']
            check(r['bank'] not in certs[n],'duplicate price')
            certs[n][r['bank']] = key,(int(r['floor']),Counter(parse_terms(r['fee'])))
    def measures():
        for z,n in enumerate(ids,1):
            k,a = certs[n]['block']
            l,b = certs[n]['soft']
            check(k==l and all(x>0 for x in (*a[1].values(),*b[1].values())),'incompatible prices')
            f = Factors(297,pool[k][0][0],frozenset())
            combined = a[0]+b[0],a[1]+b[1]
            for label,cert,scales in (('block',a,(12,24)),('soft',b,(12,24)),('sum',combined,(8,12))):
                for scale in scales:
                    meter = Budget(products=2500000,slots=1000000)
                    simple,t = '-','-'
                    loose,tail,status = '-','-','ok'
                    try:
                        simple,t,w,_ = scheme(f,cert,scale,meter)
                        totals = scalar(f,(simple,w),meter)
                        loose = sum(totals.values())
                        tail = sum(v for i,v in totals.items() if i>=t)
                    except Overflow as e:
                        status = str(e)
                    yield n,*k,label,scale,simple,t,status,meter.work,meter.bins,loose,tail
            print('Compatible rounding',z,n,flush=True)
    table(dest/'round.tsv',FIELDS,measures())


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('cuts','proof','data','dest'):
        p.add_argument(name,type=Path)
    a = p.parse_args()
    audit()
    run(a.cuts,a.proof,a.data,a.dest)
