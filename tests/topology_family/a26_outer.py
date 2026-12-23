"""Look for a second obligatory display outside the clades of the old predicate."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, table
from a19_repack_branch import Queue
from a22_signed import product
from a23_overlay import FILTER, term_rows
from a23_signed import volume
from a24_pressure import core
from a24_search import clipped, engine, finish, prune, rank
from a25_exterior import offers
from a26_queue import prior

LIMIT = 576
SMALL = 32
WIDTH = 4
TRACE = ('box piece path small offered fresh width distinct visited screens prices strict '
         'pivots products terms before after')


def cohort(pool):
    counts = Counter(k[0] for k in pool)
    return {k:int(counts[k[0]]<=SMALL) for i,k in enumerate(rank(pool))
            if i<LIMIT or counts[k[0]]<=SMALL}


def cover(q,k,v,old,small):
    a,b = v[:2]
    # Give a small box the chance to close without enumerating its members.
    if small and q.trial(k,(a,b),'whole',set(),set())[0]:
        return {},(0,0,0,0,0,0)
    _,order = offers(q,a,b)
    # A preference only. The screen has to prove that even a tree satisfying
    # every old predicate needs another display.
    fresh = [x for _,x in order if x not in old]
    active,screens = core(q.bank.screen,v,fresh+[x for _,x in order if x in old])
    if active is None:
        return {(a,b):1},(len(order),len(fresh),-1,0,0,screens)
    skipped, union = frozenset(), Counter()
    for j,x in enumerate(x for _,x in reversed(order) if x in active):
        yes,no = a|{x}, b|skipped
        if j==WIDTH:
            union[a,no] += 1
            union[a,no|active] -= 1
            break
        skipped = skipped|{x}
        _,why,yes,_ = q.bank.screen.close(yes,no,True)
        screens += 1
        if why in ('cross','debit'):
            continue
        union[yes,no] += 1
        total,seq = offers(q,yes,no)
        # Try an independent obligation first, then reopen the complete menu.
        last = None
        for scale in (1000,10):
            mass, batch = 0,set()
            for price,y in seq:
                if scale==1000 and y in old:
                    continue
                if (mass+price)*scale>total:
                    break
                batch.add(y)
                mass += price
            if batch==last:
                continue
            last = batch
            if q.trial(k,(yes,no),f'{j}.{scale}',set(),batch)[0]:
                union[yes,no|batch] -= 1
                break
    return {p:c for p,c in union.items() if c},(len(order),len(fresh),len(active),
                                             len(active-old),len(skipped),screens)


def run(root,data,fit):
    pool,filters = prior(data)
    bank,solver = engine(data,fit)
    q = Queue(bank,root,solver,'outer')
    rows,changes = [],[]
    for i,(k,small) in enumerate(cohort(pool).items(),1):
        v,_,_,label,before = pool[k]
        strict,pivots,old = q.calls['strict'],q.pivots,sum(q.calls.values())
        used = set().union(*(a|b for a,b in filters.get(label,{})))
        union,stats = cover(q,k,v,used,small)
        if not fit:
            current = clipped(v,filters,label)
            check(volume(current)==before,'incoming count')
            joint = prune(product(current,union))
            after = volume(joint)
            check(after<=before,'invalid exterior count')
            if after<before and after:
                changes.extend(term_rows(k,joint))
            gains = q.calls['strict']-strict
            rows.append((*k,small,*stats,sum(q.calls.values())-old-gains,gains,q.pivots-pivots,
                         len(current)*len(union),len(joint),before,after))
        if i%24==0:
            print('outer',i,q.calls['strict'],q.pivots,flush=True)
    finish(q)
    if not fit:
        table(root/'trace-outer.tsv',TRACE,rows)
        table(root/'filters-outer.tsv',FILTER,changes)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.fit)
