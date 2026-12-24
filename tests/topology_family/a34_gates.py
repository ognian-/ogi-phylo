"""Pay conditional integer work only where removing a small block can lower a cut."""
from collections import Counter
from copy import copy
from fractions import Fraction
from time import process_time_ns

from a19_repack import check, records, masks
from a24_volume import Factors
from a27_soft import Layers
from a28_reprice import Results
from a28_tail import Overflow
from a30_read import aligned
from a32_moment import bound as moment
from a33_condition import intersect
from a33_flow import bound
from a33_reduce import Verify
from a33_tight import augment, KEY
from a34_display import translate
from a34_price import transferable


SCALES = (8,16,24)
WIDTH = 5
ROUNDS = 4
ADDRESS = 'rank box piece path'
CELL = KEY+' status required forbidden volume s8 s16 s24 best'
SUMMARY = ADDRESS+' groups paths boxes depth edges steps before plain priced final'
PAID = ADDRESS+' step group route boxes tried retired before potential after'
TIME = ADDRESS+' cells conflicts moments skipped tests profile_ns augment_ns'
BILL = 'cells conflicts moments skipped tests profile_ns augment_ns inner_nodes inner_pivots inner_ns inner_strict inner_complete'


def walk(a,path,t):
    if t.upper():
        yield (a,path),t
        for label,child in t.kids:
            yield from walk(a,label,child)


def quote(key,narrow,out):
    if narrow is None:
        out.add((*key,'conflict','-','-',0,'-','-','-',0))
        return 0,0,0,0
    req,ban,tests,_ = narrow
    f = Factors(297,req,frozenset())
    options = []
    for scale in SCALES:
        try:
            options.append(moment(f,tests[1],scale)[2])
        except Overflow:
            options.append('-')
    upper = min([f.total]+[z for z in options if z!='-'])
    out.add((*key,'live',masks(req),masks(ban),f.total,*options,upper))
    return f.total,upper,len(options),options.count('-')


def read(key,cells):
    q = next(cells)
    aligned(q,KEY,key)
    m,u = int(q['volume']),int(q['best'])
    tests = [q['s'+str(scale)] for scale in SCALES]
    hits = [int(x) for x in tests if x!='-']
    if q['status']=='conflict':
        check(not hits and m==u==0,'bad closed branch')
        return 0,0,0,0
    check(q['status']=='live' and m>0 and all(0<=v<=m for v in hits) and u==min([m]+hits),
          'wrong branch envelope')
    return m,u,len(tests),tests.count('-')


def candidate(caps,paths,matrix,columns,previous,excluded):
    """Estimate a full row knockout. A failed trial keeps the cell at its old cap."""
    queue = []
    tests = 0
    for a,path in paths:
        if (a,path) in excluded:
            continue
        def slot(b):
            return min(matrix[(a,path[:j]),b] for j in range(1,len(path)+1))
        inside = [b for b in columns if slot(b)]
        if not 0<len(inside)<=WIDTH:
            continue
        deletion = matrix|{((a,path),b):0 for b in inside}
        after = caps(deletion)
        tests += 1
        check(after<=previous,'wrong trial flow')
        if after<previous:
            queue.append((Fraction(after-previous,len(inside)),len(inside),len(path),a,path,
                          sorted(inside,key=lambda b:(-slot(b),b)),after))
    return tests,min(queue)[3:] if queue else None


def run(root,data,models,states,roots,previous,panel,mode):
    ledger,fit = mode=='ledger',mode=='fit'
    replay = mode in ('ledger','check')
    path,stamp = root/'box-cells.tsv',root/'box-times.tsv'
    cells = iter(records(path,CELL.split())) if ledger else Results(path,CELL,replay)
    times = Results(stamp,TIME,False) if fit else iter(records(stamp,TIME.split()))
    summary = Results(root/'d10-boxes.tsv',SUMMARY,replay)
    actions = Results(root/'d10-interventions.tsv',PAID,replay)
    proof = Verify(root,data,mode)
    soft = None
    stamps = Counter()
    stages = [previous.copy() for i in range(4)]
    for n,state in states.items():
        if n not in previous or not state.pending or not previous[n]:
            continue
        parent = (n,*panel.keys[n])
        columns = {b:previous[n] for b in state.pending}
        groups = {a:t for a,t in roots.items() if a[0]==n and t.upper()}
        paths = {k:v for a,t in groups.items() for k,v in walk(a,'r',t)}
        check(paths and len(groups)==len({a[-1] for a in groups}),'unpaid or ambiguous group')
        tree = max(len(path) for a,path in paths)-1
        matrix,plain,boxes = {},{},{}
        work = Counter()
        start = process_time_ns()
        if not ledger:
            model = models[n]
            p,stack,need,ban,bank = model
            if soft is None:
                soft = Layers(297,{i:bank.proof.cols[i-1] for i in bank.copies})
            check([b for b,box in stack]==state.pending,'wrong pending boxes')
        for (a,path),node in paths.items():
            for j,b in enumerate(columns):
                key = *parent,b,a[-1],path
                k = (a,path),b
                if ledger:
                    trial = read(key,cells)
                else:
                    narrow = intersect(model,stack[j][1],node,{},soft)
                    trial = quote(key,narrow,cells)
                    if narrow:
                        boxes[k] = narrow[3]
                raw,price,calls,limited = trial
                plain[k],matrix[k] = raw,price
                work.update(cells=1,conflicts=int(not raw),moments=calls,skipped=limited)
        original = matrix.copy()
        def caps(values):
            return min(previous[n],bound(groups,columns,values,tree)[0])
        last = caps(matrix)
        excluded = set()
        spent = 0
        for step in range(1,ROUNDS+1):
            if not last:
                break
            trials,offer = candidate(caps,paths,matrix,columns,last,excluded)
            work.update(tests=trials)
            if not offer:
                break
            a,path,order,after = offer
            excluded.add((a,path))
            proof.solvers.clear()
            begin = process_time_ns()
            if not ledger:
                # The inherited LP has its original indexing. Append certified
                # rows, then strengthen it inside these signed conditions.
                q = copy(p)
                index = {i:j for j,i in enumerate(bank.copies)}
                q.rows = p.rows+[translate(p,index,need,row) for row in transferable(root)
                                 if row not in state.bank]
                q = augment(n,q,paths[a,path],soft)
            work['augment_ns'] += process_time_ns()-begin
            before = last
            tried = retired = 0
            for b in order:
                key = *parent,b,a[-1],path
                k = (a,path),b
                args = () if ledger else (q,boxes[k])
                begin = process_time_ns()
                matrix[k] = proof.visit(key,matrix[k],*args)
                spent += process_time_ns()-begin
                tried += 1
                last = caps(matrix)
                if matrix[k]:
                    break
                retired += 1
                if last==after:
                    break
            check(after<=last<=before and (retired<len(order) or after==last),'changed cut estimate')
            actions.add((*parent,step,a[-1],path,len(order),tried,retired,before,after,last))
        for depth in sorted({0,min(2,tree),tree}):
            initial = min(previous[n],bound(groups,columns,plain,depth)[0])
            cost,edges,steps = bound(groups,columns,original,depth)
            coarse = min(previous[n],cost)
            final = min(previous[n],bound(groups,columns,matrix,depth)[0])
            check(final<=coarse<=initial,'weakened intersection')
            summary.add((*parent,len(groups),len(paths),len(columns),depth,edges,steps,
                         previous[n],initial,coarse,final))
            if depth==0:
                stages[0][n] = coarse
            if depth==tree:
                stages[1][n],stages[2][n],stages[3][n] = min(stages[0][n],initial),coarse,final
                check(last==final,'lost inner cut')
        work['profile_ns'] = process_time_ns()-start-spent-work['augment_ns']
        if fit:
            times.add((*parent,*(work[k] for k in TIME.split()[4:])))
        else:
            t = next(times)
            aligned(t,' '.join(TIME.split()[:-2]),(*parent,*(work[k] for k in TIME.split()[4:-2])))
            check(int(t['profile_ns'])>0 and (int(t['augment_ns'])>0)==bool(excluded),'unpaid gates')
            for k in TIME.split()[4:]:
                stamps[k] += int(t[k])
        if not ledger:
            print(n,'intersections',dict(work),'purchases',len(excluded),flush=True)
    stamps.update(proof.finish())
    summary.finish()
    actions.finish()
    if ledger:
        check(next(cells,None) is None,'unread intersection')
    else:
        cells.finish()
    if fit:
        times.finish()
    else:
        check(next(times,None) is None,'unread intersection charge')
    return stages,stamps
