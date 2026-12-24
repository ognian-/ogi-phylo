"""Price pending boxes and their intersections with increasingly fine signed rows."""
from collections import Counter
from time import process_time_ns

from a19_repack import check, records, masks
from a19_repack_rows import terms, parse_terms
from a24_volume import Factors
from a27_soft import Layers
from a28_cut_display import Proposer
from a28_reprice import Results
from a28_tail import Overflow
from a30_read import aligned
from a32_boxes import ID, PRICE, TIME
from a32_moment import bound as moment
from a33_condition import intersect
from a33_flow import bound
from a33_tight import Fit, KEY
from a33_reduce import Verify

DEPTH = 2
SCALES = (4,8,16,24)
CARD = KEY+' label scale marks threshold loss upper'
CELL = KEY+' status required forbidden volume branch_only group_only joint focused focused_group best'
SUMMARY = 'rank box piece path groups paths boxes depth edges steps before columns direct cut best inner'


def relevant(roots,n):
    groups = {a:top for a,top in roots.items() if a[0]==n and top.upper()}
    def walk(k,t):
        if t.upper():
            yield k,t
            if len(k)<=DEPTH:
                for q,v in t.kids:
                    yield from walk(q,v)
    paths = [(a,k,t) for a,top in groups.items() for k,t in walk('r',top)]
    return groups,paths


def quote(tag,narrow,cards,cells):
    if narrow is None:
        cells.add((*tag,'conflict','-','-',0,0,'-','-','-','-',0))
        return 0,0,0
    req,ban,tests,_ = narrow
    f = Factors(297,req,frozenset())
    options = []
    calls = 0
    for label,price in zip(('branch','group','combined','focused','focused_group'),tests):
        best = f.total
        for scale in SCALES:
            calls += 1
            try:
                h,loss,z = moment(f,price,scale)
            except Overflow:
                h = loss = '-'
                z = f.total
            cards.add((*tag,label,scale,len(price[1]),h,loss,z))
            best = min(best,z)
        options.append(best)
    best = min(options)
    cells.add((*tag,'live',masks(req),masks(ban),f.total,*options,
               *(['-']*(5-len(options))),best))
    return best,calls,min(options[:3])


def read(tag,group,cards,cells,direct):
    q = next(cells)
    aligned(q,KEY,tag)
    amount,calls = int(q['best']),0
    base = amount
    if q['status']=='conflict':
        check(amount==int(q['volume'])==0,'credited invalid hierarchy')
    else:
        check(q['status']=='live' and amount>=0,'invalid box volume')
        best = int(q['volume'])
        tests = [('branch','branch_only'),('group','group_only'),('combined','joint')]
        if group and tag[-1]=='r':
            direct.request(tag)
            tests.extend([('focused','focused'),('focused_group','focused_group')])
        for label,name in tests[:5 if group else 1]:
            m = int(q['volume'])
            for scale in SCALES:
                r = next(cards)
                calls += 1
                aligned(r,KEY+' label scale',(*tag,label,scale))
                check(0<=int(r['upper'])<=int(q['volume']),'invalid weighted sum')
                m = min(m,int(r['upper']))
            check(m==int(q[name]),'wrong scale envelope')
            best = min(best,m)
            if label in ('branch','combined'):
                base = best
        check(amount==best,'wrong box reading')
    return amount,calls,base


def run(root,data,models,states,roots,previous,panel,mode):
    ledger = mode=='ledger'
    fit = mode=='fit'
    replay = mode=='check'
    def output(name,header):
        path = root/(name+'.tsv')
        return iter(records(path,header.split())) if ledger else Results(path,header,replay)
    prices = root/'box-prices.tsv'
    old = iter(records(prices,PRICE.split())) if not fit else None
    sheet = Results(prices,PRICE,not fit) if not ledger else None
    cards = output('box-cards',CARD)
    cells = output('box-cells',CELL)
    summary = Results(root/'d10-boxes.tsv',SUMMARY,replay or ledger)
    stamp = root/'box-times.tsv'
    times = (Results(stamp,TIME,False) if fit else iter(records(stamp,TIME.split())))
    stages = [previous.copy() for i in range(DEPTH+3)]
    bill = Counter()
    soft = None
    direct = Fit(root,mode)
    proof = Verify(root,data,mode)
    for n,state in states.items():
        if not state.pending or not previous[n]:
            continue
        groups,paths = relevant(roots,n)
        check(groups and paths,'unpaid group intersection')
        columns,matrix,plain,inner = {},{},{},{}
        if not ledger:
            model = models[n]
            p,stack,need,ban,bank = model
            if soft is None:
                soft = Layers(297,{i:bank.proof.cols[i-1] for i in bank.copies})
            check([b for b,box in stack]==state.pending,'wrong pending boxes')
            solver = None
        for pos,b in enumerate(state.pending):
            tag = (n,*panel.keys[n],b)
            if not ledger:
                box = stack[pos][1]
            start = process_time_ns()
            if fit:
                if solver is None:
                    objective = p.objective+[0]*(len(p.bounds)-len(p.objective))
                    check(len(objective)==len(p.bounds),'wrong clade costs')
                    solver = Proposer(p,objective)
                _,pivots,dual = solver.solve(box)
            else:
                r = next(old)
                aligned(r,ID,tag)
                pivots,dual = int(r['pivots']),parse_terms(r['weights'])
                t = next(times)
                aligned(t,ID+' pivots',(*tag,pivots))
            check(pivots>=0,'wrong box pivots')
            if not ledger:
                original,p.bounds = p.bounds,box
                cert = p.prove(dual)
                p.bounds = original
                sheet.add((*tag,pivots,cert[0],terms(cert[1]),terms(dual)))
            elapsed = process_time_ns()-start
            start = process_time_ns()
            calls = 0
            focused = 0
            for a,label,node in [(None,'-',None),*paths]:
                key = *tag,(a[-1] if a else 0),label
                if ledger:
                    value,count,basic = read(key,a,cards,cells,direct)
                else:
                    narrow = intersect(model,box,node,dual,soft)
                    if a and label=='r' and narrow is not None:
                        begin = process_time_ns()
                        direct.request(key,p,narrow[3],narrow[2],node,soft)
                        focused += process_time_ns()-begin
                    value,count,basic = quote(key,narrow,cards,cells)
                calls += count
                if a:
                    matrix[(a,label),b] = value
                    plain[(a,label),b] = basic
                    if label=='r' and value:
                        begin = process_time_ns()
                        args = () if ledger else (direct.models[n,a[-1]],narrow[3])
                        value = proof.visit(key,value,*args)
                        focused += process_time_ns()-begin
                    inner[(a,label),b] = value
                else:
                    columns[b] = value
            if fit:
                times.add((*tag,pivots,elapsed,len(paths)+1,calls,process_time_ns()-start-focused))
            else:
                check(int(t['bounds'])==calls and int(t['cells'])==len(paths)+1 and
                      min(int(t[k]) for k in ('fit_ns','bound_ns'))>0,'unpaid box')
                bill.update({k:int(t[k]) for k in ('pivots','fit_ns','cells','bounds','bound_ns')})
                bill['boxes'] += 1
            if not ledger:
                print(n,b,'rows',len(paths),'tests',calls,flush=True)
        col = sum(columns.values())
        last = stages[0][n] = min(col,previous[n])
        for depth in range(DEPTH+1):
            cut,edges,steps = bound(groups,columns,matrix,depth)
            basic = bound(groups,columns,plain,depth)[0]
            check(cut<=basic and min(cut,previous[n])<=last,'weakened intersection')
            stages[depth+1][n] = last = min(previous[n],cut)
            after = bound(groups,columns,inner,depth)[0]
            check(after<=cut,'lost signed exclusion')
            stages[-1][n] = min(after,last)
            summary.add((n,*panel.keys[n],len(groups),len(paths),len(columns),depth,edges,steps,
                         previous[n],col,basic,cut,last,stages[-1][n]))
    bill.update(direct.finish())
    bill.update(proof.finish())
    summary.finish()
    if not ledger:
        for record in (sheet,cards,cells):
            record.finish()
    if fit:
        times.finish()
    else:
        check(next(old,None) is None and next(times,None) is None,'unread box price')
        if ledger:
            check(next(cards,None) is None and next(cells,None) is None,'unused intersection')
    return stages,bill
