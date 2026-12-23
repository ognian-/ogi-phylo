"""Reallocate paired d10 proof operations by the surviving signed count."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path

from a19_repack import ARCHIVES, check, masks, pin, table
from a19_repack_branch import Queue
from a23_overlay import read_polynomials
from a23_priority import load
from a23_signed import volume
from a24_search import clipped, engine, finish, rank
from a25_search import BILLS, partition, reduce_side, store, write

PREV = 'larch3-A25-B25.utnRMJaI'
FILES = {
    'leaves-17.tsv': '7cfe643238cd500ee5da8eeebca0061d246b98e1cdccf12d961c77827b00ba21',
    'origins-17.tsv': '00d841f5d4428a471d0edb54f0bcdb621c6223191b3486af1b1ab3c7c04866e5',
    'filters.tsv': '72f6b7391849080a841d8903439f1c545789b0fe37cd41071cdece8fad60a8e8',
}
CAP = 192
HALF = 96
ARMS = {'queue': ('live', 'batch16', 'breadth', 'trim', 'switch'), 'quote': ('price',)}
RUN = 'arm step box piece path prefix acquisition'
ACQUIRE = 'acquisition box piece path prefix branch pivot cells before after ' + BILLS


def prior(data):
    src = data/PREV/'proof'
    for name,value in FILES.items():
        pin(src/name,value)
    return load(src,17), read_polynomials(src/'filters.tsv')


def choose(arm, mass, prefix, initial):
    # All available regions participate, including the untouched tail.
    width = {'batch16':16, 'breadth':CAP, 'price':HALF}.get(arm,1)
    eligible = (k for k,m in mass.items() if m and len(prefix.get(k,''))<4)
    return sorted(eligible,key=lambda k:(-mass[k],initial[k]))[:width]


def next_move(arm, prefix, before, after):
    if arm=='price':
        return 'L'
    if arm=='trim':
        return 'T'
    if arm=='switch':
        # Reuse a productive trim. Escalate after a weak trim, then reset.
        return 'L' if prefix.endswith('T') and 2*after>before else 'T'
    return 'TLTL'[len(prefix)]


def acquire(q, k, previous, prefix):
    bill = Counter()
    group = dict(previous)
    branch = min(group,key=lambda p:(-group[p][-1],p))
    before = sum(c[-1] for c in group.values())
    strict,pivots = q.calls['strict'],q.pivots
    pivot,sides = partition(q,group.pop(branch),bill)
    for suffix,side in sides:
        path = branch+suffix
        child = reduce_side(q,k,side,prefix[-1],prefix+'.'+path,bill)
        if child:
            group[path] = child
    bill['strict'] = q.calls['strict']-strict
    bill['pivots'] = q.pivots-pivots
    after = sum(c[-1] for c in group.values())
    check(after<=before,'mass grew')
    return group, (*k,prefix,branch or '.',masks([pivot] if pivot else []),
                   len(group),before,after,*(bill[x] for x in BILLS.split()))


def run(root,data,task,fit):
    pool,filters = prior(data)
    initial = {k:i for i,k in enumerate(rank(pool))}
    bank,solver = engine(data,fit)
    q = Queue(bank,root,solver,task)
    cache, receipts, runs = {}, [], []
    for arm in ARMS[task]:
        mass = {k:r[-1] for k,r in pool.items()}
        prefix, previous, trace = {}, {}, []
        budget = HALF if arm=='price' else CAP
        while len(trace)<budget:
            batch = choose(arm,mass,prefix,initial)
            check(batch,'exhausted candidates')
            for k in batch[:budget-len(trace)]:
                old = prefix.get(k,'')
                path = old+next_move(arm,old,previous.get(k,mass[k]),mass[k])
                if (k,path) not in cache:
                    v,_,_,label,start = pool[k]
                    if not old:
                        terms = clipped(v,filters,label)
                        check(volume(terms)==start,'incorrect initial signed count')
                        group = {'':(v[:2],terms,start)}
                    else:
                        group = cache[k,old][0]
                    group,row = acquire(q,k,group,path)
                    receipts.append((len(receipts)+1,*row))
                    cache[k,path] = group,len(receipts)
                group,serial = cache[k,path]
                _,*row = receipts[serial-1]
                check(mass[k]==row[7],'inconsistent prefix')
                trace.append((*k,len(path),path[-1],*row[4:]))
                previous[k],mass[k],prefix[k] = mass[k],row[8],path
                runs.append((arm,len(trace),*k,path,serial))
                if len(trace)%8==0:
                    print(task,arm,len(trace),len(receipts),q.pivots,sum(mass.values())/sum(r[-1] for r in pool.values()),flush=True)
        if not fit:
            live,index = {},{}
            for k,path in prefix.items():
                store(q,k,cache[k,path][0],live,index)
            write(root,arm,live,index,trace)
    finish(q)
    if not fit:
        table(root/f'acquisition-{task}.tsv',ACQUIRE,receipts)
        table(root/f'order-{task}.tsv',RUN,runs)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('task',choices=ARMS)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.task,args.fit)
