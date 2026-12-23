"""Audit queue decisions, logical work and a finite hindsight allocation bound."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from pathlib import Path

from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import TRIAL
from a20_allpairs import key
from a23_priority import load
from a24_search import rank
from a25_search import BILLS, TRACE
from a25_work import work
from a26_focus import TRACE as FOCUS, SIZE, HELD, DEPTH
from a26_outer import TRACE as OUTER, cohort
from a26_queue import ACQUIRE, ARMS, CAP, HALF, PREV, RUN, choose, next_move

FIELDS = 'pressure lp pivots multipliers marginals terms prices histograms recounts'.split()
OP = 'pressure lp lp_strict screen_strict multipliers '+BILLS
CAPS = range(16,CAP+1,16)


def meter(root,task):
    """Attach the full bill for each trial, also when a prefix gets reused."""
    pending = iter(records(root/f'trials-{task}.tsv',TRIAL.split()))
    actual = []
    for r in records(root/f'acquisition-{task}.tsv',ACQUIRE.split()):
        check(int(r['acquisition'])==len(actual)+1,'wrong purchase number')
        b = Counter({x:int(r[x]) for x in BILLS.split()})
        check(min(b.values())>=0,'negative work')
        b['pressure'] = b['closures']+b['screens']+b['prices']
        pivots = 0
        for _ in range(b['prices']):
            t = next(pending)
            check(key(t)==key(r) and t['question'].split('.')[0]==r['prefix'],'trial scope')
            if t['pressure'] in ('debit','cross'):
                b['screen_strict'] += 1
            else:
                b['lp'] += 1
                b['lp_strict'] += int(t['strict'])
                b['multipliers'] += 0 if t['packing']=='-' else len(t['packing'].split(','))
            pivots += int(t['pivots'])
        check(pivots==b['pivots'] and b['lp_strict']+b['screen_strict']==b['strict'],'receipt work')
        actual.append((r,b))
    check(next(pending,None) is None,'unaccounted receipt')
    return actual


def schedules(root,pool,task):
    actual = meter(root,task)
    order = iter(records(root/f'order-{task}.tsv',RUN.split()))
    initial = {k:i for i,k in enumerate(rank(pool))}
    paid = {}
    for arm in ARMS[task]:
        trace = list(records(root/f'trace-{arm}.tsv',TRACE.split()))
        budget = HALF if arm=='price' else CAP
        check(len(trace)==budget,'missing purchase')
        mass = {k:r[-1] for k,r in pool.items()}
        paths,previous = {},{}
        bill = Counter()
        out = []
        while len(out)<budget:
            batch = choose(arm,mass,paths,initial)
            check(batch,'incomplete schedule')
            for k in batch[:budget-len(out)]:
                old = paths.get(k,'')
                path = old+next_move(arm,old,previous.get(k,mass[k]),mass[k])
                i = len(out)
                ref = next(order)
                seq = paid.setdefault((k,path),len(paid)+1)
                check((ref['arm'],int(ref['step']),key(ref),ref['prefix'],int(ref['acquisition']))
                      ==(arm,i+1,k,path,seq),'wrong live priority or acquisition')
                r,b = actual[seq-1]
                row = trace[i]
                check(key(row)==k==key(r) and row['move']==path[-1] and int(row['round'])==len(path)
                      and r['prefix']==path and all(r[s]==row[s] for s in TRACE.split()[5:])
                      and mass[k]==int(r['before'])>=int(r['after'])>=0,'changed trajectory')
                previous[k],mass[k],paths[k] = mass[k],int(r['after']),path
                bill.update(b)
                out.append((len(paths),sum(v==0 for v in mass.values()),sum(mass.values()),bill.copy()))
        yield arm,out
    check(next(order,None) is None and len(paid)==len(actual),'surplus operation')


def hindsight(pool,receipts):
    """One observed path per address, never two conflicting instructions."""
    choices = defaultdict(dict)
    for r,b in receipts:
        k = key(r)
        path = r['prefix']
        total = b.copy()
        if path[:-1]:
            total.update(choices[k][path[:-1]][1])
        choices[k][path] = int(r['after']),total
    # Maximize the gain at *at most* the indicated number of moves.
    dp = [(0,Counter()) for _ in range(CAP+1)]
    for k in sorted(choices):
        prev = dp.copy()
        for path,(m,work) in sorted(choices[k].items()):
            d = len(path)
            delta = pool[k][-1]-m
            for j in range(d,CAP+1):
                gain,bill = prev[j-d]
                if gain+delta>dp[j][0]:
                    dp[j] = gain+delta,bill+work
    return dp


def focused(root,pool,name,keys):
    # Reorder only the independent within-address prefixes. Costed in
    # operations and separately in closures, screens, queries and terms.
    group = defaultdict(list)
    for r in records(root/f'trace-{name}.tsv',FOCUS.split()):
        k = key(r)
        prev = group[k]
        before = prev[-1][0] if prev else pool[k][-1]
        check(int(r['depth'])==len(prev)+1<=DEPTH and before==int(r['before'])>0
              and 0<=int(r['after'])<=before,'bad focused prefix')
        bill = Counter({x:int(r[x]) for x in ('closures','screens','queries','terms')})
        prev.append((int(r['after']),bill))
    check(list(group)==keys and all(len(v)==DEPTH or not v[-1][0] for v in group.values()),
          'short focused history')
    opening = {k:pool[k][-1] for k in group}
    dp = [0]
    for k,path in group.items():
        values = [opening[k]]+[m for m,b in path]
        dp = [min(dp[j-i]+m for i,m in enumerate(values) if 0<=j-i<len(dp))
              for j in range(len(dp)+len(path))]
    rows = []
    for arm,width in [('live',1),('batch16',16),('breadth',len(keys))]:
        current = opening.copy()
        depth,bill = Counter(),Counter()
        j = 0
        while j<len(dp)-1:
            available = [k for k in group if depth[k]<len(group[k])]
            for k in sorted(available,key=lambda a:-current[a])[:width]:
                current[k],cost = group[k][depth[k]]
                bill.update(cost)
                depth[k] += 1
                j += 1
                m = sum(current.values())
                check(m>=dp[j],'better than exact allocation')
                if j%8==0 or j+1==len(dp):
                    rows.append((arm,j,len(depth),sum(not v for v in current.values()),
                                 *(bill[x] for x in ('closures','screens','queries','terms')),
                                 sum(opening.values()),m,dp[j]))
    table(root/f'd10-{name}.tsv','arm budget origins empty closures screens queries terms before effective optimal',rows)


def run(root,data):
    pool = load(data/PREV/'proof',17)
    focused(root,pool,'focus',rank(pool)[:SIZE])
    focused(root,pool,'held',rank(pool)[SIZE:SIZE+HELD])
    start = sum(r[-1] for r in pool.values())
    curves,charges,acquired = {},[],[]
    for task in ARMS:
        curves.update(schedules(root,pool,task))
        receipts = meter(root,task)
        acquired.extend(receipts)
        charges.append(work(root,task,[r for r,b in receipts]))
    outer = list(records(root/'trace-outer.tsv',OUTER.split()))
    check([key(r) for r in outer]==list(cohort(pool)),'wrong exterior')
    charges.append(work(root,'outer',outer))
    table(root/'d10-work.tsv','arm addresses pressure strict_before_lp lp strict_lp pivots multipliers',charges)
    dp = hindsight(pool,acquired)
    rows,guards = [],[]
    for arm,points in curves.items():
        for i in CAPS:
            if i>len(points):
                break
            parents,closed,left,bill = points[i-1]
            check(left>=start-dp[i][0],'missed feasible allocation')
            rows.append((arm,i,parents,closed,*(bill[f] for f in OP.split()),left))
            for control in ('breadth','live','price'):
                if i>len(curves[control]):
                    continue
                _,_,before,ceiling = curves[control][i-1]
                j = 0
                while j<i and all(points[j][-1][x]<=ceiling[x] for x in FIELDS):
                    j += 1
                guards.append((control,arm,i,j,before,points[j-1][2] if j else start))
    table(root/'d10-queues.tsv','arm budget parents closed '+OP+' effective',rows)
    table(root/'d10-caps.tsv','control arm budget affordable control_count effective',guards)
    table(root/'d10-allocation.tsv','budget '+' '.join(FIELDS)+' effective',
          ((i,*(dp[i][1][f] for f in FIELDS),start-dp[i][0]) for i in CAPS))


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    run(args.root,args.data)
