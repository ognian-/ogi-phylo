"""Skip products above the scalar tail cutoff and measure separately from A28's fixed arms."""
from argparse import ArgumentParser
from bisect import bisect_right
from collections import Counter, defaultdict
from pathlib import Path
from random import Random

from a19_repack import check,table,records
from a19_repack_rows import parse_terms
from a24_volume import Factors
from a27_modes_base import population
from a28_cut_round import scheme
from a28_tail import Budget,Problem,Overflow,Polys,scalar
from joint import resolutions

LIMIT = 12500000
FIELDS = 'rank box piece path bank scale threshold status products skipped slots matched tail'


class Sparse(Polys):
    """Multiply only pairs whose total deficit still fits. Account for the rest."""
    def multiply(self,p,q):
        if len(p)<len(q):
            p,q = q,p
        d = self.degree
        order = sorted(q.items(),key=lambda z:z[0]%d)
        ys = [i%d for i,_ in order]
        spans = [(i,x,bisect_right(ys,self.dx-i%d)) for i,x in p.items()]
        work = sum(n for i,x,n in spans)
        self.budget.charge(work)
        self.budget.skipped += len(p)*len(q)-work
        z = defaultdict(int)
        for i,x,n in spans:
            for j,y in order[:n]:
                z[i+j] += x*y
        return self.trimmed(z)


def count(f,threshold,w,meter):
    meter.skipped = 0
    groups = defaultdict(dict)
    for x,v in sorted(w.items()):
        node,y = f.locate(x)
        check(x not in f.need and y and y not in groups[node],'bad clade')
        groups[node][y] = v,0
    parts = [Problem(len(f.parts[node]),g,meter) for node,g in groups.items()]
    top = sum(p.mx for p in parts)
    if top<threshold:
        return 0
    ops = Sparse(top-threshold,0,meter)
    factor,poly = f.total,{0:1}
    for p in parts:
        factor,r = divmod(factor,resolutions(p.n))
        check(r==0,'wrong factor')
        poly = ops.multiply(poly,ops.local(p))
    check(all(0<=i<=top-threshold and x>0 for i,x in poly.items()),'wrong deficit')
    total = sum(poly.values())*factor
    check(0<=total<=f.total,'bad count')
    return total


def audit():
    from b21_distance_literal import clades,trees
    sets = [clades(t)[1]-{63} for t in trees(range(6))]
    rng = Random(2858)
    savings = 0
    for z in range(128):
        need = frozenset(rng.sample(sorted(rng.choice(sets)),z%4))
        tops = [s for s in sets if need<=s]
        w = {x:rng.randint(1,32) for x in sorted(set.union(*tops)-need)}
        h = [sum(w.get(x,0) for x in s) for s in tops]
        f = Factors(6,need,frozenset())
        t = rng.randrange(max(h)+2)
        meter = Budget()
        check(count(f,t,w,meter)==sum(x>=t for x in h)==sum(scalar(f,(t,w),Budget()).values()),
              'lost price or spurious coefficient')
        savings += meter.skipped
    check(savings,'no savings')
    print('Sparse multiplication matched 128 literal scalar tails,',savings,'skipped products')


def select(src,proof):
    # The preceding panel precedes the optional joint-display trials in this ordering.
    vals = {int(r['rank']):int(r['best']) for r in records(proof/'d10-price-limits.tsv')}
    for name in ('d10-cuts-trials.tsv','first/d10-cuts-first.tsv','later/d10-cuts-later.tsv'):
        for r in records(src/name):
            if int(r['strict']):
                vals[int(r['rank'])] = 0
    for r in records(src/'round.tsv'):
        if r['status']=='ok':
            n = int(r['rank'])
            vals[n] = min(vals[n],int(r['tail']))
    return sorted(vals,key=lambda n:(-vals[n],n))[:16]


def run(src,proof,data,dest):
    ids = select(src,proof)
    pool = population(data)
    certs = defaultdict(dict)
    for r in records(proof/'d10-coefficients.tsv'):
        n = int(r['rank'])
        if n in ids:
            key = int(r['box']),int(r['piece']),r['path']
            certs[n][r['bank']] = key,(int(r['floor']),Counter(parse_terms(r['fee'])))
    old = {(int(r['rank']),r['bank'],int(r['scale'])):r for r in records(src/'round.tsv')}

    def measures():
        for z,n in enumerate(ids,1):
            k,a = certs[n]['block']
            l,b = certs[n]['soft']
            check(k==l and all(x>0 for x in (*a[1].values(),*b[1].values())),'incompatible prices')
            f = Factors(297,pool[k][0][0],frozenset())
            combined = a[0]+b[0],a[1]+b[1]
            for label,cert,scales in (('block',a,(12,24)),('soft',b,(12,24)),('sum',combined,(8,12))):
                for scale in scales:
                    trial = old[n,label,scale]
                    meter = Budget(products=LIMIT,slots=1000000)
                    _,t,w,_ = scheme(f,cert,scale,meter)
                    check(int(trial['compatible'])==t,'changed price')
                    status,hit = 'ok',int(trial['status']=='ok')
                    try:
                        tail = count(f,t,w,meter)
                    except Overflow as e:
                        status,tail = str(e),'-'
                    if hit:
                        check(str(tail)==trial['tail'],'sparse mismatch')
                    yield n,*k,label,scale,t,status,meter.work,meter.skipped,meter.bins,hit,tail
            print('Sparse',z,n,flush=True)
    table(dest/'sparse.tsv',FIELDS,measures())


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('src','proof','data','dest'):
        p.add_argument(name,type=Path)
    a = p.parse_args()
    audit()
    run(a.src,a.proof,a.data,a.dest)
