"""Authenticated A34 handoff including the nine outstanding 63-price stacks."""
from collections import Counter
from functools import lru_cache
from pathlib import Path
from types import SimpleNamespace

from a19_repack import check, pin, records
from a28_reprice import key
from a34_audit import stage
from a34_data import incoming as earlier
from a34_reserve import setup

A34 = 'larch3-A34-B34.5CDG4dw9/proof'
MAIN = (30,1324,1518,1963,743)
NEXT = (736,297,776,333,373)
PANEL = MAIN+NEXT
CARRY = PANEL[:-1]


@lru_cache(maxsize=1)
def incoming(data):
    src = data/A34
    manifest = Path(__file__).resolve().parents[2]/'publication/A34-B34/d10-proof.sha256'
    pin(manifest,'0e20015eba6028df40d3ed8c26feae35c88ca2686085ac344c36ecc4729c898c')
    for line in manifest.read_text().splitlines():
        digest,name = line.split()
        pin(src/name,digest)
    old,children = earlier(data)
    limits = list(records(src/'limits.tsv'))
    domains = list(records(src/'domains.tsv'))
    order = sorted((r for r in limits if int(r['effective'])),key=lambda r:(-int(r['effective']),key(r)))
    pos = {r['rank']:str(j) for j,r in enumerate(order,1)}
    check((len(limits),len(pos),len(domains))==(2092,1425,1752)
          and tuple(int(r['rank']) for r in order[:10])==PANEL,'wrong A34 priorities')
    for row,prev in zip(limits,old,strict=True):
        check((row['rank'],key(row),row['incoming'])==(prev['rank'],key(prev),prev['effective'])
              and 0<=int(row['effective'])<=int(row['incoming']),'foreign A34 parent')
    for q,r in zip(domains,(r for r in children if r['rank'] in pos),strict=True):
        check(q==dict(r,position=pos[r['rank']]),'replaced A34 child')
    return limits,domains


@lru_cache(maxsize=1)
def history(data):
    incoming(data)
    prior = stage(data/A34,data,'reserve')
    saved = {n:prior[n] for n in CARRY}
    check(all(q.pending and q.stats['spent']==63 and q.last['point']=='0'
              for q in saved.values()),'missing 63-price cover')
    return saved


@lru_cache(maxsize=1)
def initialize(data):
    old,kids = incoming(data)
    p,cells,effort = setup(data,PANEL)
    check(p.limits=={int(r['rank']):int(r['incoming']) for r in old},'wrong base ledger')
    limits = {int(r['rank']):int(r['effective']) for r in old}
    check(all(p.limits[n]==limits[n] for n in PANEL),'lost signed cap')
    check(Counter(int(r['rank']) for r in kids if int(r['rank']) in PANEL)
          ==Counter({n:{30:5,333:2,373:2}.get(n,1) for n in PANEL}),'lost signed siblings')
    # Preserve the cached predecessor panel for future runs.
    return SimpleNamespace(groups=p.groups,parents=p.parents,keys=p.keys,initial=p.initial,
                           ranks=p.ranks,limits=limits),cells,effort
