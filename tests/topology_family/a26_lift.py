"""Fresh and cross-box rank-one d10 lift proposals. Donors supply templates only."""
from collections import Counter
from pathlib import Path
from argparse import ArgumentParser

from a19_repack import check, pin, records, table
from a19_repack_rows import terms, parse_terms
from a20_separate import UNIT
from a25_lift import Ledger, value
from a25_modes_base import BASE, writer
from a25_modes import MENU as PRIOR
from a25_modes_prices import PRICES as DONORS
from a26_modes_base import WIDTH, A25, current

MENU = "rank id donor template rhs body modulus multipliers violation"
DISCOVERY = "rank box piece path local templates eligible rounded missing"
OFFER = "rank id donor template rhs body modulus multipliers violation depth"


def history(data):
    src = data/A25/"modes"
    pin(src/"menu.tsv","d046508db2a4a5fac55c91ef4daf66490be81e211aaf9c5aaab40fc31e1fbdef")
    pin(src/"base.tsv","c334957afcf2bf42c2cb8c1dea8e9b7ced1cbac0d560aebff0cec1c8d405378e")
    pin(src/"prices.tsv","3c981833507fd105a2954fdd15102abc9046298bd672bdaeb4cdead0e30b4848")
    return src


def templates(src,offset):
    boxes = {int(r["rank"]):int(r["box"]) for r in records(src/"base.tsv",BASE.split())}
    catalog = {}
    for r in records(src/"menu.tsv",PRIOR.split()):
        n,i = int(r["rank"]),int(r["id"])
        # Keep the non-unary terms. Unary slot numbers can change across
        # stages and the forced zeros and floors change across addresses.
        mult = tuple((j,t) for j,t in parse_terms(r["multipliers"]).items() if j<offset)
        shape = int(r["modulus"]),mult
        catalog.setdefault(shape,{}).setdefault(boxes[n],(n,i))
    return catalog


def localize(ledger,catalog):
    # The donor family is held out by whole original box, including ancestors.
    box = ledger.s.k[0]
    stats = Counter()
    imported = {}
    for (p,support),by_box in catalog.items():
        key = next((v for b,v in by_box.items() if b!=box),None)
        if key is None:
            continue
        stats["templates"] += 1
        if not all(j in ledger.faces for j,t in support):
            continue
        stats["eligible"] += 1
        if sum(ledger.faces[j].slack*t for j,t in support)>=(p-1)*UNIT:
            continue
        z = Counter()
        for j,t in support:
            for i,c in ledger.faces[j].body:
                z[i] += t*c
        # Use the recipient's floors for every new residue. A nonzero
        # coefficient on a perfect coordinate was already removed locally.
        proof = (p,*support,*((ledger.offset+i,-c%p) for i,c in sorted(z.items()) if c%p))
        if not sum(t*ledger.faces[j].rhs for j,t in proof[1:])%p:
            continue
        stats["rounded"] += 1
        cut = ledger.prove(proof,False)
        if value(cut,ledger.point)<0:
            imported.setdefault(cut,(*key,proof))
    return imported,stats


def line(n,i,k,t,cut,proof,ledger):
    check(ledger.prove(proof)==cut,"invalid lift derivation")
    return (n,i,k,t,cut[1],terms(dict(cut[0])),proof[0],terms(dict(proof[1:])),
            -value(cut,ledger.point))


def validate(n,ledger,items):
    cuts = []
    for j,r in enumerate(items):
        proof = (int(r["modulus"]),*parse_terms(r["multipliers"]).items())
        q = ledger.prove(proof)
        check((int(r["rank"]),int(r["id"]))==(n,j),"orphan lift")
        check(q==(tuple(parse_terms(r["body"]).items()),int(r["rhs"])) and
              -value(q,ledger.point)==int(r["violation"])>0,"invalid lift")
        cuts.append(q)
    check(len(cuts)==len(set(cuts)),"duplicate cut")
    return cuts


def generate(run,data,s):
    catalog = templates(history(data),len(s.b.rows)+len(s.cuts))
    print("distinct templates",len(catalog),flush=True)
    out = writer(run/"menu.tsv",MENU)
    work = writer(run/"discovery.tsv",DISCOVERY)
    source = records(run/"base.tsv",BASE.split())
    for n in range(1,WIDTH+1):
        r = next(source)
        check(list(r.values())[:5]==list(map(str,s.setup(n))),"wrong address")
        if s.audit(r) or r["witness"]=="-":
            continue
        ledger = Ledger(s,r)
        own = ledger.search(n+26000)
        foreign,bill = localize(ledger,catalog)
        offers = {q:(0,-1,p) for q,p in sorted(own.items())}
        offers.update((q,v) for q,v in sorted(foreign.items()) if q not in own)
        for i,(q,(donor,t,proof)) in enumerate(offers.items()):
            out.writerow(line(n,i,donor,t,q,proof,ledger))
        work.writerow((n,*s.k,len(own),bill["templates"],bill["eligible"],bill["rounded"],len(offers)-len(own)))
        print(n,len(own),len(offers)-len(own),flush=True)


if __name__=="__main__":
    p = ArgumentParser(description=__doc__)
    p.add_argument("run",type=Path)
    p.add_argument("data",type=Path)
    a = p.parse_args()
    generate(a.run,a.data,current(a.run,a.data))
