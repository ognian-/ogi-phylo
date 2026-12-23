"""Combine independently licensed d10 constraints once per disjoint A23 address."""
from argparse import ArgumentParser
from collections import Counter
from pathlib import Path
from a19_binary import independent
from a19_repack import ARCHIVES, check, records, table, Proof
from a19_repack_branch import ledger
from a20_allpairs import key
from a20_continue import excluded
from a22_signed import product
from a23_assemble import PATH, describe
from a23_overlay import FILTER, read_polynomials, restrict, term_rows
from a23_priority import load, save
from a23_signed import audit, volume
from a24_search import PREV, PANEL, prior, rank, prune
from a24_residual import LIMIT, apply_stage, baseline, stages
from a24_arithmetic import sweep


def restrict_panel(root, pool, prices, state):
    selected = rank(pool)[:PANEL]
    common = {key(r):int(r['after']) for r in records(root/'initial.tsv')}
    check(list(common)==selected,'wrong common scope')
    first = read_polynomials(root/'common.tsv')
    check(first.keys()=={k for k in selected if common[k]},'incomplete initial survivors')
    for k,m in common.items():
        check(prices[k]>=m==volume(first.get(k,{})), 'invalid common volume')
        if m < prices[k]:
            if m:
                state[k] = first[k]
            else:
                state.pop(k,None)
            prices[k] = m
    yield 'conditional'
    second = read_polynomials(root/'second.tsv')
    costs = {key(r):int(r['pooled']) for r in records(root/'d10-by-root.tsv')}
    check(costs.keys()==first.keys() and second.keys()<=costs.keys(),'lost a price')
    for k,m in costs.items():
        check(0<=m<=prices[k] and m == volume(second.get(k,{})), 'invalid joint volume')
        if m:
            state[k] = second[k]
        else:
            state.pop(k,None)
        prices[k] = m
    yield 'portfolio'


def report(root):
    details = []
    for name in ('initial','second','outer0','outer1','residual'):
        rows = list(records(root/f'trials-{name}.tsv'))
        details.append((name,len({key(r) for r in rows}),len(rows),
                        sum(int(r['strict']) for r in rows),sum(int(r['pivots']) for r in rows)))
    table(root/'core-work.tsv','stage roots trials strict pivots',details)
    rows = list(records(root/'transfer.tsv'))
    table(root/'d10-duals.tsv','source regions before after',
          ((tag,len(p),sum(int(r['before']) for r in p),sum(int(r['after']) for r in p))
           for tag in ('pressure','dual','open') for p in [[r for r in rows if r['status']==tag]]))


def combine(root,data):
    pool, filters = prior(data)
    prices,state = baseline(pool,filters)
    path = []
    def describe_stage(name):
        live = {k:v[:-1]+(prices[k],) for k,v in pool.items() if prices[k]}
        path.append(describe(name,live))
        print(name,len(live),path[-1][-1]/path[0][-1],flush=True)

    describe_stage('A23')
    for name in restrict_panel(root,pool,prices,state):
        describe_stage(name)
    for name in stages(root,pool,prices,state):
        describe_stage(name)
    incoming = {key(r):int(r['before']) for r in records(root/'residual.tsv')}
    residual = {key(r):int(r['after']) for r in records(root/'residual.tsv')}
    other = prices.keys()-set(rank(pool)[:PANEL])
    check(list(incoming)==sorted(other,key=lambda k:(-prices[k],k))[:LIMIT]
          and all(prices[k]==v for k,v in incoming.items()),'stale priority')
    apply_stage(prices,state,residual,root/'new-residual.tsv')
    describe_stage('residual')
    for name in sweep(root,data,pool,prices,state):
        describe_stage(name)
    # A positive indicator needs at least one positive term. Signs common
    # to every positive term can be promoted to the physical address.
    proof = Proof(data)
    updated, out = {}, []
    for i,(k,(v,_,child,_,_)) in enumerate(pool.items(),1):
        m = prices[k]
        if not m:
            continue
        label = None
        if k in state:
            cover = state[k]
            check(m==volume(cover),'incorrect restricted volume')
            a,b = zip(*(signs for signs,c in cover.items() if c>0))
            pos = v[0] | frozenset.intersection(*a)
            neg = v[1] | frozenset.intersection(*b)
            if (pos,neg)!=v[:2]:
                n = audit(pos,neg)
                check(m<=n<=v[2], 'invalid positive projection')
                v = pos,neg,n,proof.panel.profile(pos,neg).max_cells
                cover = prune(product(cover,{v[:2]:1}))
            check(m==volume(cover) and 0<m<=v[2],'lost support')
            if m<v[2]:
                label = k
                out.extend(term_rows(k,cover))
        check(m==v[2] or label,'missing filter')
        updated[k]=v,k,child,label,m
        if i%500==0:
            print('repacked',i,flush=True)
    save(root,'active',updated)
    table(root/'active-filter.tsv',FILTER,out)
    path.append(describe('promoted',updated))
    table(root/'progress.tsv',PATH,path)
    report(root)


def assemble(root,data):
    old,_ = prior(data)
    active = load(root,'active')
    filters = read_polynomials(root/'active-filter.tsv')
    parent = excluded(root.parent/'forecast/excluded.tsv')
    quartet = excluded(root.parent/'modes/excluded.tsv')
    models = {key(r) for r in records(root.parent/'modes/inputs.tsv')}
    wave = ledger(data/PREV/'proof',14)
    check(parent<=old.keys() and quartet<=models<=wave.keys() and len(models)==80,'foreign exclusion')
    rows = [tuple([r['stage']]+list(map(int,list(r.values())[1:]))) for r in records(root/'progress.tsv',PATH.split())]
    check(rows[-1] == describe('promoted',active),'missing active address')
    for k,(v,origin,child,label,m) in active.items():
        check(k==origin and old[k][2]==child and label in (None,k),'foreign label')
        for src in ([old[k][0],wave[child]] if child else [old[k][0]]):
            check(src[0]<=v[0] and src[1]<=v[1],'lost premise')
    # Never subtract the same tree twice, even if several parent proofs apply.
    live = {k:v for k,v in active.items() if k not in parent}
    rows.append(describe('integer_lp',live))
    live = {k:v for k,v in live.items() if v[2] not in quartet}
    rows.append(describe('higher',live))
    check(all(u[-1]>=v[-1] for u,v in zip(rows,rows[1:])),'increased upper')
    save(root,'core',live)
    used = sorted(k for k,v in live.items() if v[-2])
    table(root/'core-filter.tsv',FILTER,(r for k in used for r in term_rows(k,filters[k])))
    saved = load(root,'core')
    predicates = read_polynomials(root/'core-filter.tsv')
    check(saved==live and predicates.keys()==set(used),'incorrect final addresses')
    by_box, raw, sizes, marked = Counter(), Counter(), Counter(), Counter()
    for i,(k,(v,_,_,label,m)) in enumerate(saved.items(),1):
        check(independent(297,*v[:2])==v[2],'independent explicit count')
        check(0<m==restrict(v,predicates.get(label))<=v[2],'independent restriction')
        by_box[k[0]] += m
        raw[k[0]] += v[2]
        sizes[k[0]] += 1
        marked[k[0]] += int(label is not None)
        if i%500==0:
            print('recounted',i,flush=True)
    check(sum(by_box.values())==rows[-1][-1],'lost a box')
    table(root/'core-boxes.tsv','box regions signed explicit effective',
          ((b,sizes[b],marked[b],raw[b],m) for b,m in by_box.most_common()))
    table(root/'core-frontier.tsv',PATH,rows)
    summary = []
    for tag,pool in [('A23',old),('A24',saved)]:
        keys = rank(pool)
        for n in (1,16,96,256,512,len(keys)):
            group = [pool[k] for k in keys[:n]]
            summary.append((tag,n,sum(v[-2] is not None for v in group),len({v[-2] for v in group if v[-2]}),
                            sum(v[-1] for v in group), sum(v[-1] for v in pool.values())))
    table(root/'core-concentration.tsv','stage count signed predicates effective total',summary)
    print('final',len(saved),len(used),sum(map(len,predicates.values())),rows[-1][-1]/rows[0][-1])


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('root',type=Path)
    p.add_argument('stage',choices=('combine','assemble','both'))
    p.add_argument('--data',type=Path,default=ARCHIVES)
    args=p.parse_args()
    if args.stage != 'assemble':
        combine(args.root,args.data)
    if args.stage != 'combine':
        assemble(args.root,args.data)
