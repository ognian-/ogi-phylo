"""Reprice disjoint positive pieces of the five remaining d10 groups."""
from argparse import ArgumentParser
from itertools import combinations
from pathlib import Path

from a19_repack import check, crosses, masks, records
from a19_repack_rows import parse_terms
from a28_reprice import Results
from a29_signed import partition
from a30_data import ADDR,Panel
from a30_measure import Queries, distinct
from a30_price import Fits

WAVE = ((100,4),(1273,1),(1451,2),(1211,1),(1211,3))
LEAF = ADDR+' leaf'
PIECE = LEAF+' required forbidden'
CAP = (750000,4000000,400000)


def bids(root):
    parent = {}
    for r in records(root/'readings.tsv'):
        key = int(r['rank']),int(r['group']),r['bank']
        check(key not in parent,'duplicate group reading')
        parent[key] = int(r['threshold']),parse_terms(r['fee'])
    return parent


def split(need,ban,marks):
    """Expand Boolean choices for each mark while avoiding crossed inclusions."""
    live = [(need,ban)]
    for x in marks:
        out = []
        for u,v in live:
            if x in u|v or any(crosses(x,y) for y in u):
                out.append((u,v))
            else:
                out.extend(((u,v|{x}),(u|{x},v)))
        live = out
    return live


def separate(regions):
    for (u,v),(x,y) in combinations(regions,2):
        check(u&y or x&v or any(crosses(a,b) for a in u-x for b in x-u),
              'two positive pieces may overlap')


def pieces(group,parent):
    n,g = group.address[0],group.address[-1]
    if n==100:
        # The +111 child is already one positive piece. Expose the five
        # highest fees of its new local price, breaking ties by mask.
        check(len(group.poly)==1 and group.poly[0][0]==1,'changed rank 100')
        fee = parent[n,g,'base'][1]
        marks = sorted(fee,key=lambda x:(-fee[x],x))[:5]
        regions = split(group.need,group.ban,marks)
    else:
        positive = partition(group.poly)[1]
        check(all(z==1 for z,u,v in positive),'invalid signed partition')
        regions = [(u,v|group.ban) for z,u,v in positive]
    check(regions and all(group.need<=u and group.ban<=v and not u&v for u,v in regions),
          'weaker positive region')
    separate(regions)
    return regions


def plan(panel,parent):
    groups = {(g.address[0],g.address[-1]):g for g in panel.groups}
    for owner in WAVE:
        g = groups[owner]
        for j,(u,v) in enumerate(pieces(g,parent),1):
            yield (*g.address,j),u,v


def run(root,data,refit,replay):
    panel = Panel(data)
    parent = bids(root)
    fits = Fits(panel,data,root,'leaf-',LEAF,not refit)
    calls = Queries(root,'leaf-',LEAF,replay)
    sheet = Results(root/'pieces.tsv',PIECE,replay)
    for address,u,v in plan(panel,parent):
        sheet.add((*address,masks(u),masks(v)))
        n,g = address[0],address[-2]
        cert, = fits.issue(address,u,v,light=True)
        price = calls.round(address,'piece',u,cert,8)
        first,_ = calls.issue(address,'piece','common',[(1,None,u,frozenset())],
                            None,(price,),CAP)
        if first!=0:
            enhanced = distinct((parent[n,g,'block'],parent[n,g,'soft'],price))
            second,_ = calls.issue(address,'piece','direct',[(1,None,u,v)],None,enhanced,CAP)
            if second is not None and first is not None:
                check(second<=first,'piece relaxation dropped a hit')
    sheet.finish()
    calls.finish()
    fits.finish()


if __name__=='__main__':
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    flags = cli.add_mutually_exclusive_group()
    flags.add_argument('--check',action='store_true')
    flags.add_argument('--fit',action='store_true')
    a = cli.parse_args()
    run(a.out,a.data,a.fit,a.check)
