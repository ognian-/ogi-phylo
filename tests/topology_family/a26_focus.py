"""Exploratory repeated allocations on a small panel with a cheaper arithmetic split."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from types import SimpleNamespace
from a19_repack import ARCHIVES, check, masks, table, Proof, Screen
from a22_signed import product
from a23_overlay import FILTER, term_rows
from a23_priority import save
from a23_signed import audit, volume
from a24_pressure import core
from a24_search import clipped, prune, rank
from a25_exterior import offers
from a26_queue import prior

SIZE = 32
HELD = 64
DEPTH = 4
TRACE = 'box piece path depth branch pivot cells closures screens queries terms before after'


def refine(q,group):
    branch = min(group,key=lambda path:(-group[path][-1],path))
    (a,b),terms,m = group.pop(branch)
    _,order = offers(q,a,b)
    # Prefer a clade suggested by positive terms, then a previous omission.
    # This ranking never licenses the split or a change to the count.
    pos = set().union(*(c for (c,d),v in terms.items() if v>0))
    literals = set().union(*(c|d for c,d in terms))
    _,_,x = max(((2 if t in pos else int(t in literals),w,t) for w,t in order),default=(0,0,None))
    choices = [('1',(a|{x},b)),('0',(a,b|{x}))] if x else [('',(a,b))]
    verified = calls = screens = queries = checks = 0
    for bit,signs in choices:
        side = prune(product({signs:1},terms))
        queries += 1
        checks += len(side)
        weight = volume(side)
        verified += weight
        if not weight:
            continue
        need,ban = signs
        _,why,need,_ = q.bank.screen.close(need,ban,True)
        calls += 1
        if why in ('cross','debit'):
            continue
        _,seq = offers(q,need,ban)
        seq.sort(key=lambda t:(t[1] in literals,t))
        active,n = core(q.bank.screen,(need,ban),[y for _,y in seq])
        screens += n
        event = {(need,ban):1}
        if active is not None:
            if not active:
                continue
            event[need,ban|active] = -1
        new = prune(product(side,event))
        queries += 1
        checks += len(new)
        after = volume(new)
        check(after<=weight,'increased side')
        if after:
            group[branch+bit] = (need,ban),new,after
    check(verified==m,'missing branch')
    return branch or '.',masks([x] if x else []),len(group),calls,screens,queries,checks


def run(root,data,held):
    name = 'held' if held else 'focus'
    pool,filters = prior(data)
    proof = Proof(data)
    q = SimpleNamespace(bank=SimpleNamespace(proof=proof,screen=Screen(proof,47)),
                        targets=sorted({x for opts in proof.single.values() for g in opts for x in g}))
    rows,live,index = [],{},{}
    panel = rank(pool)[SIZE:SIZE+HELD] if held else rank(pool)[:SIZE]
    for i,k in enumerate(panel,1):
        v,_,_,label,m = pool[k]
        poly = clipped(v,filters,label)
        check(volume(poly)==m,'incoming count')
        group = {'':(v[:2],poly,m)}
        for j in range(1,DEPTH+1):
            if not group:
                break
            stats = refine(q,group)
            after = sum(c[-1] for c in group.values())
            rows.append((*k,j,*stats,m,after))
            m = after
        for path,(signs,p,m) in sorted(group.items()):
            x = (*k[:2],k[2]+':'+path)
            raw = audit(*signs)
            check(x not in live and 0<m<=raw,'bad child')
            if m<raw:
                index[x] = p
            cells = proof.panel.profile(*signs).max_cells
            live[x] = (*signs,raw,cells),k,None,x if m<raw else None,m
        print(name,i,len(rows),len(live),flush=True)
    save(root,name,live)
    table(root/f'filters-{name}.tsv',FILTER,(r for k in sorted(index) for r in term_rows(k,index[k])))
    table(root/f'trace-{name}.tsv',TRACE,rows)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--held',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.held)
