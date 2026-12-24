"""Reconstruct every queue choice and debit the observed work at matched ceilings."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_repack import table
from a25_balance import key, require, rows, unique
from a26_balance import check_leaves

PREV = 'larch3-A26-B26.aSa3Lwr5/proof/refresh'
BILLS = ['closures','screens','queries','terms']
STEPS = 'steps parents revisits closed '+' '.join(BILLS)+' before after'
TARGETS = [2048,4096,8192,12288,16384,24576]


def replay(root,data):
    prior = data/PREV
    counts = {k:int(r['effective']) for k,r in unique(prior/'origins-19.tsv').items()}
    width = Counter(key(r) for r in rows(prior/'filters.tsv'))
    order = iter(rows(root/'order.tsv'))
    records = list(rows(root/'acquired.tsv'))
    opening = sum(counts.values())
    acquired = {}
    schedules = {}
    ranked = sorted(counts,key=lambda k:(-counts[k],k))
    for arm,cap in [('open',0),('cap24',24),('cap12',12),('scaled',0),('density',0)]:
        live = {k:counts[k] for k in ranked if not cap or width[k]<=cap}
        history = {}
        scores = {}
        def update(k,largest,terms):
            if arm=='density':
                scores[k] = largest//(4+terms)
            elif arm=='scaled':
                scores[k] = largest*largest//(4+terms)
            else:
                scores[k] = live[k]
        for k in live:
            update(k,live[k],width[k] or 1)
        bill,done = Counter(),0
        total = opening
        schedule = [(0,0,0,0,0,0,0,0,opening,opening)]
        schedules[arm] = schedule
        while len(schedule)<=640 and bill['terms']<24576 and scores:
            # Dict iteration preserves initial rank on a priority tie.
            k = max(scores,key=scores.get)
            d,w = history.get(k,(0,width[k] or 1))
            step = len(schedule)
            index = acquired.setdefault((k,d+1),len(acquired)+1)
            o = next(order)
            r = records[index-1]
            require(key(r)==k and int(r['visit'])==d+1 and o['arm']==arm and
                    step==int(o['step']) and int(o['id'])==index==int(r['id']),'incorrect priority')
            require(int(r['incoming'])==w and int(r['before'])==live[k],'stale price')
            after,big,n,cells = (int(r[f]) for f in ('after','largest','next_terms','cells'))
            require(0<=big<=after<=live[k] and (after==0)==(big==0)==(n==0)==(cells==0)
                    and 0<=cells<=d+2 and after<=cells*big and n>=0,'wrong child totals')
            total -= live[k]-after
            require(int(o['remaining'])==total,'incorrect residual')
            live[k] = after
            history[k] = (d+1,n)
            if d==3 or not after:
                del scores[k]
                done += not after
            else:
                update(k,big,n)
            paid = {f:int(r[f]) for f in BILLS}
            require(min(paid.values())>=0 and 1<=paid['queries']<=4,'invalid charge')
            bill.update(paid)
            schedule.append((step,len(history),step-len(history),done,
                             *(bill[f] for f in BILLS),opening,total))
    require(next(order,None) is None and len(records)==len(acquired),'surplus operation')
    after = counts.copy()
    visited,work = Counter(),Counter()
    for r in records:
        k = key(r)
        visited[k] += 1
        require(int(r['before'])==after[k] and int(r['visit'])==visited[k],'not a prefix')
        after[k] = int(r['after'])
        work.update({f:int(r[f]) for f in BILLS})
    shared = [(len(records),len(visited),len(records)-len(visited),
               sum(not v for v in after.values()),*(work[f] for f in BILLS),opening,sum(after.values()))]
    require(all(v[-1][-1]>=sum(after.values()) for v in schedules.values()),'lost an acquisition')
    return counts,after,schedules,shared


def summaries(root,data,out):
    old,new,schedules,shared = replay(root,data)
    result,paired = [],[]
    for name,p in schedules.items():
        for j in (64,128,192,256,384,512,640):
            if j<len(p):
                result.append((name,'steps',j,*p[j]))
        for target in TARGETS:
            row = max(r for r in p if r[7]<=target)
            result.append((name,'terms',target,*row))
            for alt,q in schedules.items():
                last = max(x for x in q if all(x[f]<=row[f] for f in range(4,8)))
                paired.append((name,target,alt,*last))
        result.append((name,'stop',0,*p[-1]))
    table(out/'d10-queues.tsv','arm budget cap '+STEPS,result)
    table(out/'d10-matched.tsv','reference reference_term_limit arm '+STEPS,paired)
    table(out/'d10-shared.tsv',STEPS,shared)
    return old,new


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    for name in ('root','data','out'):
        p.add_argument(name,type=Path)
    a=p.parse_args()
    summaries(a.root,a.data,a.out)
