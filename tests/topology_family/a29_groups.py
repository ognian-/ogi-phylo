"""Reprice the third reading inside nonnegative groups of inherited signed terms."""
from argparse import ArgumentParser
from collections import defaultdict
from pathlib import Path
from tempfile import TemporaryDirectory
from time import monotonic

from a19_repack import check, masks, records
from a19_repack_rows import terms, parse_terms
from a27_entropy import Price
from a27_events import coupling
from a27_modes_base import current
from a27_soft import Layers, strengthen
from a28_reprice import Results
from a28_tight import install, verify_rows
from a29_data import Panel, RANKS
from a29_price import EXTENSION
from a29_price import strengthen_pairs, audit_rows
from a29_signed import partition

GROUP = 'rank path group members decisions leaves mass required forbidden'
BID = 'rank path group displays pairs gains rows pivots used active floor fee weights'


def groups(panel,n):
    index = 0
    for k,(m,s,poly) in panel.children[n].items():
        by_need = defaultdict(list)
        for i,(_,_,a,_) in enumerate(poly,1):
            by_need[a].append(i)
        for a,ids in by_need.items():
            index += 1
            terms = [poly[i-1] for i in ids]
            decisions,regions = partition(terms)
            check(regions and all(z==1 for z,u,v in regions),'negative or repeated signed region')
            # All terms in this group use the SAME required set. The decision
            # tree therefore certifies the grouped indicator pointwise.
            banned = frozenset.intersection(*(b for z,w,x,b in terms))
            check(s[0]<=a and s[1]<=banned,'weakened group licence')
            mass = sum(z*w for z,w,x,b in terms)
            check(0<mass<=m,'unbalanced signed group')
            address = n,k[-1],index
            yield address,ids,decisions,len(regions),mass,a,banned,terms


def run(root,data,replay,ranks=RANKS):
    start = monotonic()
    p = Panel(root,data,ranks)
    with TemporaryDirectory() as tmp:
        s = current(Path(tmp),data)
    install(s.b)
    model = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    path = root/'group-prices.tsv'
    old = iter(records(path,BID.split())) if replay else None
    sheet = Results(root/'groups.tsv',GROUP,replay)
    bids = Results(path,BID,replay)
    for n in ranks:
        parent = p.keys[n]
        outer = s.panel[parent]
        marks = set(Price(s.b,p.parents[n]).bits)
        for address,ids,visits,leaves,mass,need,ban,_ in groups(p,n):
            sheet.add((*address,','.join(map(str,ids)),visits,leaves,mass,masks(need),masks(ban)))
            # Replace only the original signed premises. The active projected
            # inequalities are relicensed on this restricted address.
            s.panel[parent] = ((need,ban,*outer[0][2:]),*outer[1:])
            s.setup(n)
            q,_ = (verify_rows if replay else coupling)(s)
            check(q.bits.keys()<=marks,'new physical display')
            strengthen(q,model,s.b,need)
            tested,extra = strengthen_pairs(q,s.b,need,model)
            if replay:
                row = next(old)
                weights,pivots = parse_terms(row['weights']),int(row['pivots'])
            else:
                weights,pivots = q.propose()
            cert = q.prove(weights)
            count = audit_rows(q,s.b,need,extra,weights)
            bids.add((*address,len(q.bits),tested,len(extra),len(q.rows),pivots,len(weights),count,
                      cert[0],terms(cert[1]),terms(weights)))
            print(*address,'terms',len(ids),'choices',leaves,'marks',len(cert[1]),
                  'active',count,f'{monotonic()-start:.1f}s',flush=True)
        s.panel[parent] = outer
    if replay:
        check(next(old,None) is None,'unapplied third price')
    sheet.finish()
    bids.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    cli.add_argument('--extension',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.check,EXTENSION if a.extension else RANKS)
