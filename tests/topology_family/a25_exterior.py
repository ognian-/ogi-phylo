"""Explore forced small disjunctions beyond the matched 96, pricing the next rare display."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import ARCHIVES, check, crosses, table
from a19_repack_branch import Queue
from a22_signed import product
from a23_overlay import FILTER, term_rows
from a23_signed import volume
from a24_pressure import core
from a24_search import PANEL, clipped, engine, finish, prune, rank
from a24_volume import Factors
from a25_search import prior

LIMIT = 384
WIDTH = 4
TRACE = 'box piece path offered width visited screens prices strict pivots products terms before after'


def offers(q, a, b):
    # The unbanned local counts are scheduling hints. Always restore all bans
    # when evaluating necessity, solving, and counting the surviving trees.
    f = Factors(q.bank.proof.n,a,frozenset())
    return f.total, sorted((f.display(x),x) for x in q.targets
                           if x not in a|b and not any(crosses(x,y) for y in a))


def cover(q,k,v):
    a,b = v[:2]
    _,order = offers(q,a,b)
    active,screens = core(q.bank.screen,v,[x for _,x in order])
    if active is None:
        return {(a,b):1},(len(order),-1,0,screens)
    skipped, union = frozenset(), Counter()
    # Disjoint by construction. Preserve every unpriced first member in the tail.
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
        batch, mass, prev = set(),0,-1
        for scale in (10000,10):
            while len(batch)<len(seq):
                price,y = seq[len(batch)]
                if (mass+price)*scale>total:
                    break
                batch.add(y)
                mass += price
            if len(batch)==prev:
                continue
            prev = len(batch)
            success,_ = q.trial(k,(yes,no),f'{j}.{scale}',set(),batch)
            if success:
                union[yes,no|batch] -= 1
                break
    return {p:c for p,c in union.items() if c},(len(order),len(active),len(skipped),screens)


def run(root,data,fit):
    pool,filters = prior(data)
    bank,solver = engine(data,fit)
    q = Queue(bank,root,solver,'exterior')
    rows,changes = [],[]
    for i,k in enumerate(rank(pool)[PANEL:PANEL+LIMIT],1):
        v,_,_,label,before = pool[k]
        strict,pivots,old = q.calls['strict'],q.pivots,sum(q.calls.values())
        union,stats = cover(q,k,v)
        if not fit:
            current = clipped(v,filters,label)
            check(volume(current)==before,'incoming count')
            joint = prune(product(current,union))
            after = volume(joint)
            check(after<=before,'invalid exterior count')
            if after<before and after:
                changes.extend(term_rows(k,joint))
            gains = q.calls['strict']-strict
            rows.append((*k,*stats,sum(q.calls.values())-old-gains,gains,q.pivots-pivots,
                         len(current)*len(union),len(joint),before,after))
        if i%24==0:
            print('exterior',i,q.calls['strict'],q.pivots,flush=True)
    finish(q)
    if not fit:
        table(root/'trace-exterior.tsv',TRACE,rows)
        table(root/'filters-exterior.tsv',FILTER,changes)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.fit)
