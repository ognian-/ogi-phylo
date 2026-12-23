"""Measure nonidentical work, and isolate the choice of the next constraint after one T."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a20_allpairs import key
from a25_search import ARMS, PANEL, PREV, TRACE
from a25_exterior import TRACE as EXTERIOR


def work(root,arm,rows):
    receipts = list(records(root/f'trials-{arm}.tsv'))
    screen = [r for r in receipts if r['pressure'] in ('debit','cross')]
    lp = [r for r in receipts if r['pressure'] not in ('debit','cross')]
    overhead = sum(int(r.get('closures',0))+int(r['screens']) for r in rows)
    check(sum(int(r['prices']) for r in rows)==len(receipts) and
          sum(int(r['strict']) for r in rows)==sum(int(r['strict']) for r in receipts) and
          sum(int(r['pivots']) for r in rows)==sum(int(r['pivots']) for r in lp),'trial join')
    total = sum(len(r['packing'].split(',')) for r in lp if r['packing']!='-')
    return (arm,len({key(r) for r in rows}),overhead+len(receipts),len(screen),len(lp),
            sum(int(r['strict']) for r in lp),sum(int(r['pivots']) for r in lp),total)


def sensitivity(root, keys, traces, data):
    """Retrospective robustness of total volume to one region or box."""
    excluded = {key(r) for r in records(root.parent/'modes'/'excluded.tsv')}
    after = {a:{k:int(traces[a][k,4]['after']) for k in keys} for a in ARMS}
    out = []
    for label,group in [('panel',keys),('unexcluded',[k for k in keys if k not in excluded])]:
        boxes = sorted({k[0] for k in group})
        totals = {a:sum(after[a][k] for k in group) for a in ARMS}
        def minima(subset):
            scores = {a:totals[a]-sum(after[a][k] for k in subset) for a in ARMS}
            return {a for a in ARMS if scores[a]==min(scores.values())}
        omit_one = [minima([k]) for k in group]
        omit_box = [minima([k for k in group if k[0]==b]) for b in boxes]
        best = {k:min(after[a][k] for a in ARMS) for k in group}
        for a in ARMS:
            out.append((label,a,len(group),len(boxes),sum(best[k]==after[a][k] for k in group),
                        sum(a in v for v in omit_one),sum(a in v for v in omit_box),
                        totals[a],sum(best.values())))
    table(root/'d10-stability.tsv',
          'scope arm parents boxes best_parent best_omit_parent best_omit_box total per_parent_min',out)
    # Hold the exterior and exclusions fixed. No arm gets to spend its
    # saved work elsewhere in this diagnostic.
    orig = {key(r):int(r['effective']) for r in records(data/PREV/'proof'/'origins-16.tsv')}
    exterior = {key(r):int(r['after']) for r in records(root/'trace-exterior.tsv')}
    rest = sum(exterior.get(k,orig[k]) for k in orig.keys()-set(keys)-excluded)
    impact = []
    for a in ARMS:
        for j in range(1,5):
            current = sum(int(traces[a][k,j]['after']) for k in keys if k not in excluded)
            impact.append((a,j,sum(orig.values()),current,rest,current+rest))
    table(root/'d10-impact.tsv','arm round baseline panel rest overall',impact)


def run(root, data=ARCHIVES):
    traces,counts = {},[]
    for name in ARMS:
        rows = list(records(root/f'trace-{name}.tsv',TRACE.split()))
        counts.append(work(root,name,rows))
        traces[name] = {(key(r),int(r['round'])):r for r in rows}
    counts.append(work(root,'exterior',list(records(root/'trace-exterior.tsv',EXTERIOR.split()))))
    table(root/'d10-work.tsv','arm addresses pressure strict_before_lp lp strict_lp pivots multipliers',counts)
    keys = [k for k,j in traces['TTLL'] if j==1]
    check(len(keys)==PANEL,'wrong work panel')
    sensitivity(root,keys,traces,data)
    rows = []
    for k in keys:
        left,right = [traces[n][k,2] for n in ('TTLL','TLTL')]
        # Both menus paid the same first trim and selected the same child.
        check(traces['TTLL'][k,1]==traces['TLTL'][k,1] and
              all(left[f]==right[f] for f in ('branch','pivot','before')),'different histories')
        a,b = int(left['after']), int(right['after'])
        rows.append((k[0],int(left['before']),a,b,a<b,a>b))
    table(root/'d10-next.tsv','box roots before second_trim next_lp trim_wins lp_wins',
          ((g,len(part),*(sum(row[j] for row in part) for j in range(1,6)))
           for g in [0]+sorted({r[0] for r in rows})
           for part in [[r for r in rows if g==0 or r[0]==g]]))
    totals = []
    for n in ARMS:
        for alt in ARMS:
            if alt==n:
                continue
            pairs = [(int(traces[n][k,4]['after']),int(traces[alt][k,4]['after'])) for k in keys]
            totals.append((n,alt,sum(x<y for x,y in pairs),sum(x==y for x,y in pairs),
                           sum(x>y for x,y in pairs),sum(max(0,y-x) for x,y in pairs)))
    table(root/'d10-paired.tsv','arm alternative smaller same larger saved_when_smaller',totals)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args = p.parse_args()
    run(args.root,args.data)
