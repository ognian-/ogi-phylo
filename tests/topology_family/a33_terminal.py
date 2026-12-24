"""Match every returned allocation to fine signed pieces. No population credit."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a27_entropy import Price
from a27_soft import Layers
from a28_cut_support import Support
from a28_reprice import Results, key
from a31_frontier import model, POINT
from a31_grid import compatible
from a32_join import Join
from a33_data import A32, SOURCE
from a33_frontier import RANKS
from a33_grow import Growth
from u30_frontier import separate, physical

ID = 'source rank box piece path wave branch'
STATS = ID+' offered fixed present regions matching consistent violations'
ROW = ID+' site paid lower condition floor'
END = ID+' source_test body rhs paid'


def shrink(sites,j,paid,need,marks,model,bank):
    # With all the retained displays, the required hierarchy alone forces
    # a higher cost. Each omitted display relaxes to the parent bound.
    def value(selected):
        return model.evaluate(need|selected)[j]-bank.proof.floor[sites[j]]
    keep = marks
    for m in sorted(marks):
        q = keep-{m}
        if value(q)>paid:
            keep = q
    check(keep and value(keep)>paid and all(value(keep-{m})<=paid for m in keep),
          'incorrect display witness')
    return keep,value(keep)


def run(root,data,regions,checking):
    s = model(data)
    scores = Layers(297,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    sites = scores.sites
    def output(label,schema):
        return Results(root/('d10-'+label+'.tsv'),schema,checking)
    table,fees,end = output('returns',STATS), output('display',ROW), output('terminal',END)
    join = grow = None
    for stage,parents in RANKS.items():
        seen = {(int(r['rank']),int(r['wave'])) for r in records(root/stage/'offers.tsv')}
        for n in parents:
            rows = [(stage,r) for r in records(root/stage/'points.tsv',POINT.split()) if int(r['rank'])==n]
            if n==374:
                path = data/A32/SOURCE[n][-1]/'points.tsv'
                rows.insert(0,('prior',[r for r in records(path,POINT.split()) if int(r['rank'])==n][-1]))
            if not rows:
                continue
            s.setup(n)
            need,ban = s.c.need,s.c.ban
            p = Price(s.b,(need,ban))
            cells = [q for a,v in regions.items() if a[0]==n for q in v]
            for label,row in rows:
                check(key(row)==s.k,'foreign returned allocation')
                wave = int(row['wave'])
                identity = (label,n,*s.k,wave,row['branch'])
                v = parse_terms(row['vector'])
                x = physical(s,v)
                pos = frozenset(a for a,k in p.bits.items() if v.get(k,0))
                u,bad = need|pos,ban|(p.bits.keys()-pos)
                check(not u&bad and compatible(u,u),'contradictory point')
                matching = [c for c in cells if not c.need&bad and not c.ban&u and compatible(c.need,u)]
                def failures(q):
                    cost = scores.evaluate(q)
                    return [j for j,i in enumerate(sites) if cost[j]-s.b.proof.floor[i]>x[i]]
                hits = failures(u)
                consistent = sum(not failures(u|c.need) for c in matching)
                for j in hits:
                    i = sites[j]
                    z,h = shrink(sites,j,x[i],need,pos,scores,s.b)
                    lo = scores.evaluate(need)[j]-s.b.proof.floor[i]
                    check(lo<=x[i]<h and len(z)>=2,'unpaid unary floor')
                    fees.add((*identity,i,x[i],lo,masks(z),h))
                request = n,(1 if label=='prior' else wave+1)
                offered = request in seen
                table.add((*identity,int(offered),len(p.bits),len(pos),len(cells),len(matching),
                           consistent,len(hits)))
                if offered:
                    seen.remove(request)
                    continue
                # A budget can expire at a returned allocation. Try all
                # separators without changing this campaign's final cover.
                if join is None:
                    join = Join(s.b)
                    grow = Growth(s.b,join.list)
                work,expanded = grow.test(x,n,wave)
                probe,paired = join.prove(s.c,x,n,wave)
                supp = []
                found = separate(Support(s),s,v,Counter(),n,wave,supp,[],[])
                cuts = [('grow',r[4],r[7]) for r in expanded]
                cuts += [('join',r[-2],r[-1]) for r in paired]
                cuts += [('support' if supp else 'quartet',terms(dict(body)),h) for body,h in found]
                for kind,body,h in cuts:
                    paid = sum(x[i]*w for i,w in parse_terms(body).items())
                    check(paid<h,'false terminal cut')
                    end.add((*identity,kind,body,h,paid))
                print('unoffered',n,wave,'tests',work[7],probe[5],'cuts',len(cuts),flush=True)
        check(not seen,'unmatched return')
    for stream in (table,fees,end):
        stream.finish()


if __name__=='__main__':
    from a33_groups import panel
    from a33_price import run as common
    from a33_screen import screen
    cli = ArgumentParser(description=__doc__)
    cli.add_argument('out',type=Path)
    cli.add_argument('data',type=Path)
    cli.add_argument('--check',action='store_true')
    a = cli.parse_args()
    caps,_ = common(a.out,a.data,'ledger')
    _,regions,_ = screen(a.out,a.data,panel(a.data),caps,'ledger')
    run(a.out,a.data,regions,a.check)
