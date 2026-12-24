"""One short signed queue on the five largest unresolved exploratory parents."""
from collections import Counter, defaultdict
from functools import lru_cache

from a19_repack import check
from a24_volume import Factors
from a28_reprice import Results
from a29_signed import partition
from a30_data import ADDR
from a31_mass import count, separate
from a31_screen import Piece
from a33_groups import Panel
from a34_data import RESERVE, incoming
from a34_refine import price, contrast, CONTROL

SIGNED = ADDR+' terms regions products slots mass initial root final'
CONTROL = CONTROL.removesuffix(' paired signed final')


@lru_cache(maxsize=1)
def setup(data,ranks):
    old,children = incoming(data)
    p = Panel(data,ranks)
    def selected(rows):
        cols = ('rank','box','piece','parent','path','arithmetic')
        return [tuple(r[k] for k in cols) for r in rows if int(r['rank']) in ranks]
    check(selected(children)==selected(p.domains),'changed signed address')
    p.limits = {int(r['rank']):int(r['effective']) for r in old}
    cells = defaultdict(list)
    regions,effort = {},{}
    for g in p.groups:
        a = g.address
        effort[a] = Counter()
        check(count(g,effort[a])==g.mass,'incorrect signed volume')
        pieces = partition(g.poly)[1]
        cells[a[:5]].extend((u,v|g.ban) for z,u,v in pieces)
        regions[a] = [Piece(j,u,v|g.ban,Factors(297,u,frozenset()).total)
                      for j,(z,u,v) in enumerate(pieces,1)]
        p.initial[a] = min(g.mass,p.limits[a[0]])
    for parts in cells.values():
        separate(parts)
    return p,regions,effort


def run(root,data,states,mode):
    ranks = tuple(n for n in RESERVE if states[n].pending)[:5]
    p,cells,effort = setup(data,ranks)
    active = p.initial
    print('reserve signed',ranks,len(active),'groups',sum(map(len,cells.values())),'pieces',flush=True)
    billed,roots,first,post,_,labels = price(root,data,mode,p,states,active,cells,short=True)
    sheet = Results(root/'d10-reserve-groups.tsv',SIGNED,mode in ('ledger','check'))
    for g in p.groups:
        a = g.address
        upper = roots[a].upper() if a in roots else 0
        sheet.add((*a,len(g.poly),g.pieces,effort[a]['products'],effort[a]['slots'],g.mass,active[a],
                   first.get(a,0),min(upper,post[a[0]])))
    sheet.finish()
    rows = [r[:-3] for r in contrast(p,billed,roots,active,post,labels)]
    return billed,post,rows
