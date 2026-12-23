"""One query can cover many rare clades. Buy an entire prefix under a union budget."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, masks, table
from a19_repack_branch import Queue
from a22_signed import product
from a23_priority import save
from a23_overlay import FILTER, term_rows
from a23_signed import volume
from a24_search import PANEL, prior, rank, clipped, order, engine, finish, prune

# Try to retain at most 1/1000 of the surviving mass first. If that
# disjunction fails, ask for a larger one. A failed trial changes nothing.
LIMITS = (1000, 10)
CHUNKS = 2


def run(root, data, chunk, fit):
    pool, filters = prior(data)
    bank, solver = engine(data,fit)
    name = f'outer{chunk}'
    q = Queue(bank, root, solver, name)
    remaining = rank(pool)[PANEL:]
    selected = remaining[:384] + sorted(remaining[384:],key=lambda k:(-pool[k][0][3],k))[:32]
    result, restrictions, work = {}, [], []
    for i,k in enumerate(selected[chunk::CHUNKS],1):
        v,_,_,label,before = pool[k]
        terms = clipped(v,filters,label)
        seq, weights = order(q,v,terms,before)
        last = []
        m = before
        for scale in LIMITS:
            batch = []
            marginal = 0
            for x in seq:
                if (marginal+weights[x])*scale > before:
                    break
                batch.append(x)
                marginal += weights[x]
            if batch == last:
                continue
            last = batch
            piv = q.pivots
            closed,_ = q.trial(k,v[:2],'rare',set(),set(batch))
            if closed and not fit:
                # The price forces some member of batch. Within the effective
                # language subtract the (possibly empty) all-absent part once.
                hit = {v[:2]:1, (v[0],v[1]|frozenset(batch)):-1}
                cover = prune(product(terms,hit))
                m = volume(cover)
                check(0 <= m <= marginal and m*scale <= before, "invalid projected volume")
                if m:
                    restrictions.extend(term_rows(k,cover))
            work.append((*k,scale,len(batch),q.pivots-piv,int(closed),before,marginal,m))
            if closed:
                break
        if not fit and m:
            result[k] = v,k,None,k if m < before else label,m
        if i%16==0:
            print(name,i,q.calls,q.pivots,flush=True)
    finish(q)
    if not fit:
        save(root,name,result)
        table(root/f'new-{name}.tsv',FILTER,restrictions)
        table(root/f'trace-{name}.tsv','box piece path scale count pivots strict before marginal after',work)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('chunk',type=int,choices=range(CHUNKS))
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.chunk,args.fit)
