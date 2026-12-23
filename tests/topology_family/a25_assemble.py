"""Reconcile the five physical covers and the independent d10 integer exclusions."""
from argparse import ArgumentParser
from collections import Counter, defaultdict
from functools import lru_cache
from itertools import combinations
from pathlib import Path

from a19_binary import independent
from a19_repack import ARCHIVES, check, records, table
from a20_allpairs import key
from a22_signed import product
from a23_assemble import PATH, describe
from a23_overlay import FILTER, read_polynomials, restrict, term_rows
from a23_priority import load, save
from a23_signed import audit, volume
from a24_search import PANEL, prune, rank
from a25_exterior import LIMIT, TRACE as EXTERIOR
from a25_search import ARMS, BILLS, TRACE, prior

MAX_PRODUCTS = 4096
MAX_TERMS = 96
SUMMARY = 'arm round parents cells improved empty ' + BILLS + ' before after'
JOINT = 'box piece path carrier cells products skipped terms before best joint excluded'


def subset(v,base):
    return base[0]<=v[0] and base[1]<=v[1]


def disjoint(cells):
    # The first branch at which two paths differ must have opposite literals.
    for (a,b),(c,d) in combinations(cells,2):
        check(a&d or b&c,'overlapping physical siblings')


def check_source(path, source):
    rows = {}
    for r in records(path,'box piece path'.split()):
        k = key(r)
        check(k not in rows and k in source,'foreign or repeated exclusion')
        rows[k] = True
    return set(rows)


def licensed(excluded,history,lifted,chain):
    check(not (history&lifted or history&chain or lifted&chain)
          and excluded==history|lifted|chain,'incomplete exclusion union')


def read_arm(root,arm,parents):
    children = load(root,arm)
    predicates = read_polynomials(root/f'filters-{arm}.tsv')
    check(predicates.keys()=={k for k,u in children.items() if u[-2]},'bad signed index')
    groups = {k:{} for k in parents}
    for x,(v,k,child,label,m) in children.items():
        check(k in groups and x[:2]==k[:2] and x[2].startswith(k[2]+':')
              and subset(v,parents[k][0]) and child is None and label in (None,x),'bad child scope')
        poly = predicates[x] if label else {v[:2]:1}
        check(0<m==volume(poly)<=v[2] and all(subset(p,v) for p in poly),'bad arm indicator')
        groups[k][x] = v,poly,m
    rows = list(records(root/f'trace-{arm}.tsv',TRACE.split()))
    order = [(k,j) for k in parents for j in range(1,len(arm)+1)]
    check([(key(r),int(r['round'])) for r in rows]==order,'missing step or address')
    ledger = []
    counts = {k:u[-1] for k,u in parents.items()}
    for j,move in enumerate(arm,1):
        block = rows[j-1::len(arm)]
        for r in block:
            k = key(r)
            check(r['move']==move and int(r['before'])==counts[k]>=int(r['after'])>=0,'wrong step')
            counts[k] = int(r['after'])
            if j==len(arm):
                check(len(groups[k])==int(r['cells']) and sum(c[-1] for c in groups[k].values())==counts[k],
                      'lost a surviving child')
                disjoint([v[:2] for v,_,_ in groups[k].values()])
        ledger.append((arm,j,len(block),sum(int(r['cells']) for r in block),
                       sum(counts[k]<parents[k][-1] for k in parents),sum(not m for m in counts.values()),
                       *(sum(int(r[field]) for r in rows if int(r['round'])<=j) for field in BILLS.split()),
                       sum(u[-1] for u in parents.values()),sum(counts.values())))
    check(sum(1 for _ in records(root/f'trials-{arm}.tsv'))==ledger[-1][SUMMARY.split().index('prices')],
          'wrong trial count')
    return groups,ledger


def overlay(groups):
    # Intersect complete indicators. No coefficient is itself evidence of a feasible tree.
    def price(a):
        return sum(m for _,_,m in groups[a].values()),sum(len(p) for _,p,_ in groups[a].values()),a
    first,*rest = sorted(groups,key=price)
    best = price(first)[0]
    cells = dict(groups[first])
    cost = skipped = 0
    for a in rest:
        union = Counter()
        for _,poly,_ in groups[a].values():
            union.update(poly)
        union = {k:c for k,c in union.items() if c}
        for x,(v,poly,m) in list(cells.items()):
            # A skipped intersection keeps the previous licensed upper unchanged.
            if len(poly)*len(union)>MAX_PRODUCTS:
                skipped += 1
                continue
            cost += len(poly)*len(union)
            combined = prune(product(poly,union))
            left = volume(combined)
            check(left<=m,'larger intersection')
            if not left:
                del cells[x]
            elif len(combined)>MAX_TERMS:
                skipped += 1
            elif (left,len(combined))<(m,len(poly)):
                cells[x] = v,combined,left
    return first,best,cells,cost,skipped


def panel(root,source,excluded,ready):
    keys = rank(source)[:PANEL]
    parents = {k:source[k] for k in keys}
    arms,summary = {},{}
    for name in ready:
        check(name in ARMS and name not in arms,'unexpected arm')
        groups,ledger = read_arm(root,name,parents)
        summary[name] = ledger
        arms[name] = groups
        print('arm',name,ledger[-1][-1]/ledger[-1][-2],flush=True)
    check(set(arms)==set(ARMS),'incomplete schedules')
    table(root/'d10-schedules.tsv',SUMMARY,(row for a in ARMS for row in summary[a]))
    rows,settled,results = [],{},[]
    for k in keys:
        choices = {a:arms[a][k] for a in ARMS}
        first,best,cells,cost,skipped = overlay(choices)
        m = sum(r[-1] for r in cells.values())
        terms = sum(len(r[1]) for r in cells.values())
        check(m<=best<=parents[k][-1],'bad selection')
        rows.append((*k,first,len(cells),cost,skipped,terms,parents[k][-1],best,m,int(k in excluded)))
        results.append((*k,parents[k][-1],*(sum(z[-1] for z in choices[a].values()) for a in ARMS),m))
        settled[k] = cells
    table(root/'joint.tsv',JOINT,rows)
    table(root/'d10-portfolio.tsv','box piece path before '+' '.join(ARMS)+' joint',results)
    table(root/'d10-panel.tsv','box parents excluded products skipped before best joint live',
          ((b,len(group),sum(r[-1] for r in group),sum(r[5] for r in group),sum(r[6] for r in group),
            *(sum(r[j] for r in group) for j in (-4,-3,-2)),sum(r[-2] for r in group if not r[-1]))
           for b in [0]+sorted({k[0] for k in keys})
           for group in [[r for r in rows if not b or r[0]==b]]))
    return settled


def exterior(root,source):
    rows = list(records(root/'trace-exterior.tsv',EXTERIOR.split()))
    check([key(r) for r in rows]==rank(source)[PANEL:PANEL+LIMIT],'wrong exterior panel')
    updates = read_polynomials(root/'filters-exterior.tsv')
    costs = {key(r):int(r['after']) for r in rows}
    check(updates.keys()=={k for k,m in costs.items() if 0<m<source[k][-1]},'missing exterior predicate')
    for r in rows:
        k = key(r)
        check(source[k][-1]==int(r['before'])>=costs[k]>=0,'wrong exterior mass')
        if k in updates:
            check(costs[k]==restrict(source[k][0],updates[k]),'exterior replay')
    totals = 'visited screens prices strict pivots products terms before after'
    def summarize(group):
        return (len(group),sum(int(r['before'])>int(r['after']) for r in group),
                sum(not int(r['after']) for r in group),
                *(sum(int(r[f]) for r in group) for f in totals.split()))
    check(sum(int(r['prices']) for r in rows)==sum(1 for _ in records(root/'trials-exterior.tsv')),
          'wrong exterior trials')
    table(root/'d10-exterior.tsv','width parents improved closed '+totals,
          [(w,*summarize([r for r in rows if int(r['width'])==w]))
           for w in sorted({int(r['width']) for r in rows})]+[('all',*summarize(rows))])
    return costs,updates


@lru_cache(maxsize=4096)
def count(signs,entries):
    # The cache includes both physical signs and the complete signed indicator.
    raw = independent(297,*signs)
    return raw,restrict((*signs,raw),dict(entries) if entries else None)


def recount(v,poly,m):
    raw,effective = count(v[:2],frozenset(poly.items()) if poly else None)
    check(raw==v[2] and effective==m,'invalid final filter or independent volume')


def report(root,base,live,used):
    sums = defaultdict(Counter)
    for k,(v,origin,_,label,m) in live.items():
        check(0<m<=base[origin][-1] and subset(v,base[origin][0]),'escaped address')
        recount(v,used.get(label),m)
        row = sums[k[0]]
        row.update(dict(regions=1,signed=int(bool(label)),terms=len(used.get(label,{})),explicit=v[2],effective=m))
    fields = 'regions signed terms explicit effective'
    table(root/'d10-boxes.tsv','box '+fields,((b,*(sums[b][f] for f in fields.split()))
          for b in sorted(sums,key=lambda b:(-sums[b]['effective'],b))))
    sizes = []
    for tag,pool in [('A24',base),('A25',live)]:
        keys = rank(pool)
        for n in (1,16,96,256,512,len(keys)):
            group = [pool[k] for k in keys[:n]]
            sizes.append((tag,n,sum(r[-2] is not None for r in group),
                          sum(r[-1] for r in group),sum(r[-1] for r in pool.values())))
    table(root/'d10-concentration.tsv','stage count signed effective total',sizes)


def run(root,data,ready=ARMS):
    source,filters = prior(data)
    other = root.parent/'modes'
    excluded = check_source(other/'excluded.tsv',source)
    history = check_source(other/'base-excluded.tsv',source)
    lifted = check_source(other/'lift-excluded.tsv',source)
    chain = check_source(other/'chain-excluded.tsv',source)
    licensed(excluded,history,lifted,chain)
    costs,updates = exterior(root,source)
    # These addresses remain intact through the matched comparison. Check
    # their counts while the independent arms are being replayed.
    for i,k in enumerate(rank(source)[PANEL:],1):
        v,_,_,label,m = source[k]
        if k not in excluded and costs.get(k,m):
            recount(v,updates.get(k,filters.get(label)),costs.get(k,m))
        if i%256==0:
            print('audited exterior',i,flush=True)
    settled = panel(root,source,excluded,ready)
    steps = [describe('A24',source)]
    pool,used = {},{}
    def insert(k,origin,v,poly,m):
        check(k not in pool and 0<m<=v[2] and (poly or m==v[2]),'bad insert')
        label = k if m<v[2] else None
        if label:
            used[k] = poly
        pool[k] = v,origin,None,label,m
    for k,(v,_,_,label,m) in source.items():
        if k in settled:
            for x,(w,p,n) in settled[k].items():
                insert(x,k,w,p,n)
        else:
            insert(k,k,v,filters.get(label),m)
    steps.append(describe('panel',pool))
    for k,m in costs.items():
        if m==source[k][-1]:
            continue
        v = pool.pop(k)[0]
        used.pop(k,None)
        if m:
            insert(k,k,v,updates[k],m)
    steps.append(describe('exterior',pool))
    for name,drop in [('transfer',history),('lift',lifted),('chain',chain)]:
        for x in [x for x,v in pool.items() if v[1] in drop]:
            del pool[x]
            used.pop(x,None)
        steps.append(describe(name,pool))
    check(all(u[-1]>=v[-1] for u,v in zip(steps,steps[1:])),'increasing count')
    table(root/'d10-frontier.tsv',PATH,steps)
    save(root,17,pool)
    table(root/'filters.tsv',FILTER,(r for k in sorted(used) for r in term_rows(k,used[k])))
    saved = load(root,17)
    actual = read_polynomials(root/'filters.tsv')
    check(pool==saved and actual==used,'storage round trip')
    print('checking',len(saved),len(used),sum(map(len,used.values())),steps[0][-1]/steps[-1][-1],flush=True)
    report(root,source,saved,actual)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    run(args.root,args.data)
