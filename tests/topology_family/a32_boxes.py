"""Price the remaining integer boxes, then join them to disjoint signed row groups.

A true topology can choose one feasible integer assignment, hence one pending
branch. Bounds from different branch models may overlap on unassigned trees.
A cut of this rectangular table is valid for every such choice.
"""
from collections import Counter
from time import process_time_ns

from a19_repack import check, records, crosses, masks, parse
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a28_cut_display import Proposer
from a28_reprice import Results
from a28_tail import Overflow
from a30_read import aligned
from a31_grid import compatible
from a31_report import owner
from a32_join import MAIN
from a32_moment import bound,SCALES

ID = 'rank box piece path branch'
PRICE = ID+' pivots floor fee weights'
CELL = ID+' group status displays required forbidden volume branch_only group_only joint best'
TIME = ID+' pivots fit_ns cells bounds bound_ns'
BLOCK = ID+' group label scale marks threshold loss upper'
STATS = 'rank groups branches incoming prior box_sum cell_sum individual cut side'

def restrict(cert,u,v):
    floor,fees = cert
    floor -= sum(fees.get(x,0) for x in u)
    return floor,{x:w for x,w in fees.items() if x not in u|v and compatible(u,[x])}


def combine(a,b):
    return a[0]+b[0],Counter(a[1])+Counter(b[1])


def closure(u,v,events):
    while True:
        if u&v or not compatible(u,u):
            return None
        before = u
        for pool in events:
            options = [q for q in pool if not q&v and compatible(u,q)]
            if not options:
                return None
            u = u|frozenset.intersection(*options)
        if u==before:
            return u


def licences(model,box):
    p,stack,need,ban,bank = model
    u = need|frozenset(x for x,j in p.bits.items() if box[j][0]==1)
    v = ban|frozenset(x for x,j in p.bits.items() if box[j][1]==0)
    events = [bank.proof.single[i] for j,i in enumerate(bank.copies) if box[j][1]==0]
    return u,v,events


def joined(rows,columns,cell):
    """Minimum over row subsets, with best expenditure per remaining column."""
    order = sorted(rows)
    check(len(order)<=10,'unexpectedly wide signed table')
    best = None
    for bits in range(1<<len(order)):
        chosen = [a for k,a in enumerate(order) if bits>>k&1]
        cut = sum(n for a,n in rows.items() if a not in chosen)
        cut += sum(min(n,sum(cell[a,b] for a in chosen)) for b,n in columns.items())
        if best is None or cut<best[0]:
            best = cut,chosen
    return best


def panel(root):
    initial = {}
    local = {}
    for r in records(root/'queue-prices.tsv'):
        if r['route']=='r':
            a = owner(r)
            check(a not in local,'repeated root')
            local[a] = int(r['floor']),parse_terms(r['fee'])
    for r in records(root/'queue-rights.tsv'):
        if r['route']=='r':
            a = owner(r)
            check(a not in initial,'repeated signs')
            initial[a] = parse(r['required']),parse(r['forbidden'])
    check(local.keys()==initial.keys(),'unlicensed root')
    return local,initial


def solve(root,data,models,states,study,limits,keys,mode):
    prior = study.joined
    local,initial = panel(root)
    check(set(local)=={a for a,v in study.base.items() if v},'different signed groups')
    tsv = lambda name,header: Results(root/(name+'.tsv'),header,mode=='check')
    address = root/'box-prices.tsv'
    old = iter(records(address,PRICE.split())) if mode!='fit' else None
    sheet = Results(address,PRICE,mode!='fit')
    cards = tsv('box-cards',BLOCK)
    cells = tsv('box-cells',CELL)
    summary = tsv('d10-boxes',STATS)
    if mode=='fit':
        clock = tsv('box-times',TIME)
    table = {}
    for n,state in states.items():
        p,stack,need,ban,bank = models[n]
        check([branch for branch,box in stack]==state.pending,'lost box names')
        if not stack:
            continue
        if n in MAIN:
            rows = {a:v for a,v in prior.items() if a[0]==n and v}
        else:
            rows = {}
        columns,matrix = {},{}
        solver = None
        for branch,box in stack:
            tag = (n,*keys[n],branch)
            start = process_time_ns()
            if mode=='fit':
                if solver is None:
                    objective = p.objective+[0]*(len(p.bounds)-len(p.objective))
                    check(len(objective)==len(p.bounds),'wrong clade costs')
                    solver = Proposer(p,objective)
                _,pivots,dual = solver.solve(box)
            else:
                r = next(old)
                aligned(r,ID,tag)
                pivots,dual = int(r['pivots']),parse_terms(r['weights'])
            check(pivots>=0,'wrong box pivots')
            old_box,p.bounds = p.bounds,box
            cert = p.prove(dual)
            p.bounds = old_box
            sheet.add((*tag,pivots,cert[0],terms(cert[1]),terms(dual)))
            elapsed = process_time_ns()-start
            start = process_time_ns()
            u,v,events = licences(models[n],box)
            calls = 0
            for a in (None,*rows):
                group = a[-1] if a else 0
                x,y = initial[a] if a else (need,ban)
                req,forbidden = closure(u|x,v|y,events),v|y
                if req is None:
                    cells.add((*tag,group,'conflict',0,'-',masks(forbidden),0,0,'-','-',0))
                    answer = 0
                else:
                    f = Factors(297,req,frozenset())
                    prices = [restrict(cert,req,forbidden)]
                    if a:
                        prices.append(restrict(local[a],req,forbidden))
                        prices.append(combine(*prices))
                    upper = []
                    for label,price in zip(('branch','group','combined'),prices):
                        best = f.total
                        for scale in SCALES:
                            calls += 1
                            try:
                                h,loss,z = bound(f,price,scale)
                            except Overflow:
                                h = loss = '-'
                                z = f.total
                            cards.add((*tag,group,label,scale,len(price[1]),h,loss,z))
                            best = min(best,z)
                        upper.append(best)
                    answer = min(upper)
                    cells.add((*tag,group,'live',len(req-need),masks(req),masks(forbidden),f.total,
                               *upper,*(['-']*(3-len(upper))),answer))
                if a:
                    matrix[a,branch] = answer
                else:
                    columns[branch] = answer
            if mode=='fit':
                clock.add((*tag,pivots,elapsed,1+len(rows),calls,process_time_ns()-start))
            print(n,branch,pivots,'branch digits',len(str(columns[branch])),'tests',calls,flush=True)
        stats = combine_table(n,limits[n],rows,columns,matrix)
        summary.add(stats)
        table[n] = stats
    if mode=='fit':
        clock.finish()
    else:
        check(next(old,None) is None,'unread box price')
    for output in (sheet,cards,cells,summary):
        output.finish()
    return table


def combine_table(n,base,rows,columns,matrix):
    col = sum(columns.values())
    if n in MAIN:
        right = min(sum(rows.values()),base)
        cut,side = joined(rows,columns,matrix)
        whole = sum(matrix.values())
        individual = sum(min(z,sum(matrix[a,b] for b in columns)) for a,z in rows.items())
        check(cut<=min(individual,col,whole,sum(rows.values())),'lost cut')
    else:
        right,cut,side = base,col,[]
        whole = individual = '-'
    return n,len(rows),len(columns),base,right,col,whole,individual,min(base,cut),(
        ','.join(str(a[-1]) for a in side) or '-')


def ledger(root,states,study,limits,keys):
    prices = iter(records(root/'box-prices.tsv',PRICE.split()))
    times = iter(records(root/'box-times.tsv',TIME.split()))
    cells = iter(records(root/'box-cells.tsv',CELL.split()))
    cards = iter(records(root/'box-cards.tsv',BLOCK.split()))
    summary = iter(records(root/'d10-boxes.tsv',STATS.split()))
    table = {}
    bill = Counter()
    for n,state in states.items():
        if not state.pending:
            continue
        rows = {a:z for a,z in study.joined.items() if a[0]==n and z}
        groups = [None,*rows]
        columns,matrix = {},{}
        for b in state.pending:
            tag = n,*keys[n],b
            p,t = next(prices),next(times)
            aligned(p,ID,tag)
            aligned(t,ID+' pivots',(*tag,p['pivots']))
            calls = 0
            for a in groups:
                q = next(cells)
                group = a[-1] if a else 0
                aligned(q,ID+' group',(*tag,group))
                value = int(q['best'])
                if q['status']=='conflict':
                    check(value==int(q['volume'])==0,'credited invalid hierarchy')
                else:
                    check(q['status']=='live' and value>=0,'invalid box volume')
                    best = int(q['volume'])
                    for label,key0 in [('branch','branch_only'),('group','group_only'),('combined','joint')][:3 if a else 1]:
                        m = int(q['volume'])
                        for scale in SCALES:
                            r = next(cards)
                            calls += 1
                            aligned(r,ID+' group label scale',(*tag,group,label,scale))
                            m = min(m,int(r['upper']))
                        check(m==int(q[key0]),'wrong scale envelope')
                        best = min(best,m)
                    check(value==best,'wrong box reading')
                if a:
                    matrix[a,b] = value
                else:
                    columns[b] = value
            check(int(t['bounds'])==calls and int(t['cells'])==len(groups) and
                  min(int(t[k]) for k in ('fit_ns','bound_ns'))>0,'unpaid box')
            bill.update({k:int(t[k]) for k in ('pivots','fit_ns','cells','bounds','bound_ns')})
            bill['boxes'] += 1
        table[n] = combine_table(n,limits[n],rows,columns,matrix)
        aligned(next(summary),STATS,table[n])
    check(all(next(seq,None) is None for seq in (prices,times,cells,cards,summary)),'unused box data')
    return table,bill
