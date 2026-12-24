"""Third d10 price conditioned on pairs of physical display variables."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic

from a19_repack import check, crosses, pin, records
from a19_repack_rows import terms, parse_terms
from a27_events import coupling
from a27_lift_follow import soft
from a27_modes_base import current
from a27_soft import Layers, strengthen
from a28_reprice import Results, key
from a28_tight import install, verify_rows
from independent import hierarchy

BASE = 'larch3-A28-B28.6yV6R34x'
RANKS = (586,1632,100)
EXTENSION = (502,1546,2106)
FIELDS = 'rank box piece path displays pairs gains rows pivots used active floor fee weights'


def inputs(data,ranks=RANKS):
    src = data/BASE
    result = {n:{} for n in ranks}
    path = src/'proof/d10-coefficients.tsv'
    pin(path,'6d4052453104361b05dbdbb7a89ecfa3c18ecccab5cfd47da42e006c6d94a8cf')
    for r in records(path):
        n = int(r['rank'])
        if n in result:
            result[n][r['bank']] = key(r),(int(r['floor']),parse_terms(r['fee']))
    check(all(set(v)=={'block','soft'} for v in result.values()),'missing parent prices')
    return result


def strengthen_pairs(p,b,need,model):
    # At (z_x,z_y)=(1,1) the new row attains the conditioned site minimum.
    # At the two edges it attains the corresponding one-mark minima.
    sites = model.sites
    def floors(required):
        return [max(score-b.proof.floor[i],p.bounds[j][0])
                for j,(score,i) in enumerate(zip(model.evaluate(required),sites,strict=True))]
    single = {x:floors(need|{x}) for x in p.bits}
    active = {}
    tested = 0
    for x,y in combinations(sorted(p.bits),2):
        if crosses(x,y):
            continue
        tested += 1
        for j,h in enumerate(floors(need|{x,y})):
            u,v = single[x][j],single[y][j]
            check(h>=max(u,v),'lost conditional floor')
            if h>u+v-p.bounds[j][0]:
                active[len(p.rows)] = j,x,y
                p.rows.append((((j,1),(p.bits[x],v-h),(p.bits[y],u-h)),u+v-h))
    return tested,active


def audit_rows(p,b,need,active,weights):
    # Recompute the four corners for each paid new row using the separate
    # one-site Sankoff evaluator. Parent site floors were established in A28.
    paid = active.keys()&weights.keys()
    for r in sorted(paid):
        j,x,y = active[r]
        site = tuple(b.copies)[j]
        body,rhs = p.rows[r]
        for add in (set(),{x},{y},{x,y}):
            parts = hierarchy(297,sorted(need|add|{(1<<297)-1}))
            floor = max(p.bounds[j][0],soft(parts,b.proof.cols[site-1])-b.proof.floor[site])
            value = floor+body[1][1]*(x in add)+body[2][1]*(y in add)
            check(value>=rhs and (not add or value==rhs),'invalid priced corner')
    return len(paid)


def run(root,data,replay,ranks=RANKS):
    start = monotonic()
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp),data)
    install(s.b)
    model = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    prior = inputs(data,ranks)
    path = root/'third.tsv'
    old = list(records(path,FIELDS.split())) if replay else None
    if replay:
        check(len(old)==len(ranks),'wrong third panel')
    writer = Results(path,FIELDS,replay)
    for pos,n in enumerate(ranks):
        s.setup(n)
        k = s.k
        check(all(k==v[0] for v in prior[n].values()),'stale parent address')
        p,_ = (verify_rows if replay else coupling)(s)
        need = s.panel[k][0][0]
        strengthen(p,model,s.b,need)
        tested,extra = strengthen_pairs(p,s.b,need,model)
        if replay:
            weights,pivots = parse_terms(old[pos]['weights']),int(old[pos]['pivots'])
        else:
            # Give an extra unit of rarity weight to a clade unpriced by
            # both earlier banks. This changes only the proposal objective.
            for x,i in p.bits.items():
                if not any(x in cert[1] for _,cert in prior[n].values()):
                    p.objective[i] *= 2
            weights,pivots = p.propose()
        certificate = p.prove(weights)
        count = audit_rows(p,s.b,need,extra,weights)
        check(certificate not in [v[1] for v in prior[n].values()],'duplicate third reading')
        writer.add((n,*k,len(p.bits),tested,len(extra),len(p.rows),pivots,len(weights),count,
                    certificate[0],terms(certificate[1]),terms(weights)))
        print(n,len(p.bits),tested,len(extra),count,len(certificate[1]),f'{monotonic()-start:.1f}s',flush=True)
    writer.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    cli.add_argument('--extension',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check,EXTENSION if a.extension else RANKS)
