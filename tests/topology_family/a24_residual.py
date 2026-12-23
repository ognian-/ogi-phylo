"""One more conditional purchase on the heaviest survivors outside the locked study."""
from argparse import ArgumentParser
from pathlib import Path
from a19_repack import ARCHIVES, check, records, table
from a19_repack_branch import Queue
from a20_allpairs import key
from a23_priority import load
from a23_overlay import FILTER, read_polynomials, term_rows
from a23_signed import volume
from a24_search import prior, rank, PANEL, engine, clipped, order, finish
from a24_threshold import CHUNKS
from a24_portfolio import restrict_to
from a24_transfer import outside

LIMIT = 256


def apply_stage(prices, state, updates, file):
    recipes = read_polynomials(file)
    check(recipes.keys() == {k for k,m in updates.items() if 0 < m < prices[k]},
          'missing or unexpected predicates')
    for k,m in updates.items():
        check(0<=m<=prices[k],'invalid narrowing')
        if m < prices[k]:
            if m:
                state[k] = recipes[k]
            else:
                state.pop(k,None)
            prices[k] = m


def baseline(pool,filters):
    prices = {k:v[-1] for k,v in pool.items()}
    state = {k:clipped(v,filters,label) for k,(v,_,_,label,_) in pool.items() if label}
    check(all(volume(terms)==prices[k] for k,terms in state.items()),'wrong signed carry')
    return prices,state


def stages(root,pool,prices,state):
    selected = outside(pool)
    for j in range(CHUNKS):
        keys = selected[j::CHUNKS]
        covered = load(root,f'outer{j}')
        trace = {}
        for r in records(root/f'trace-outer{j}.tsv'):
            k = key(r)
            check(k in prices and int(r['before']) == prices[k] and
                  (k not in trace or trace[k]['strict']=='0'), 'stale outer trial')
            trace[k] = r
        check(list(trace)==keys,'missing outer trial')
        changes = {k:int(r['after']) for k,r in trace.items()}
        check(covered.keys()=={k for k in keys if changes[k]} and
              all(covered[k][0]==pool[k][0] and covered[k][-1]==changes[k] for k in covered)
              and all(changes[k]==prices[k] or trace[k]['strict']=='1' for k in keys),
              'missing live address or unsupported omission')
        apply_stage(prices,state,changes,root/f'new-outer{j}.tsv')
    yield 'outer'
    used = set(selected)
    tail = [k for k in rank(pool)[PANEL:] if k not in used][:512]
    updates = {}
    for k,r in zip(tail,records(root/'transfer.tsv'),strict=True):
        check(key(r)==k and int(r['before'])==prices[k] and
              (r['status'] in ('pressure','dual') or
               (r['status']=='open' and int(r['after'])==prices[k])),'foreign transfer')
        updates[k] = int(r['after'])
    apply_stage(prices,state,updates,root/'new-transfer.tsv')
    yield 'transfer'


def run(root,data,fit):
    pool,filters = prior(data)
    prices,state = baseline(pool,filters)
    list(stages(root,pool,prices,state))
    live = prices.keys()-set(rank(pool)[:PANEL])
    ordered = sorted(live,key=lambda k:(-prices[k],k))[:LIMIT]
    bank, solver = engine(data,fit)
    q = Queue(bank, root, solver,'residual')
    receipts, reports = [], []
    for i,k in enumerate(ordered,1):
        v = pool[k][0]
        before = m = prices[k]
        current = state.get(k,{v[:2]:1})
        seq,costs = order(q,v,current,before)
        last = frozenset()
        tests = 0
        start = q.pivots
        for scale in (1000,10):
            pivots = set()
            cost = 0
            for x in seq:
                if scale*(cost+costs[x]) > before:
                    break
                pivots.add(x)
                cost += costs[x]
            if pivots == last:
                continue
            last = frozenset(pivots)
            tests += 1
            if q.trial(k,v[:2],'conditional',set(),pivots)[0]:
                if not fit:
                    narrow = restrict_to(v,current,last)
                    m = volume(narrow)
                    check(m<=cost and m*scale<=before,'invalid residual bound')
                    if m:
                        receipts.extend(term_rows(k,narrow))
                break
        reports.append((*k,len(current),tests,q.pivots-start,before,m))
        if i%16==0:
            print('residual',i,q.calls,q.pivots,flush=True)
    finish(q)
    if not fit:
        table(root/'new-residual.tsv',FILTER,receipts)
        table(root/'residual.tsv','box piece path terms queries pivots before after',reports)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('--data',type=Path,default=ARCHIVES)
    p.add_argument('--fit',action='store_true')
    args=p.parse_args()
    run(args.root,args.data,args.fit)
