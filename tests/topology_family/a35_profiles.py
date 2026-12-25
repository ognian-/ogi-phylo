"""Rejoin all active signed descendants to the integer cover before fitting anew."""
from collections import Counter
from time import process_time_ns

from a19_repack import check, records, masks
from a24_volume import Factors
from a27_soft import Layers
from a28_reprice import Results
from a30_read import aligned
from a33_condition import intersect
from a33_flow import bound
from a33_reduce import Verify
from a33_tight import augment, KEY
from a34_gates import walk, candidate, ROUNDS, PAID, ADDRESS

CELL = KEY+' required forbidden volume'
SUMMARY = 'phase '+ADDRESS+' groups paths boxes depth edges steps before plain final'
TIME = ADDRESS+' paths cells conflicts tests profile_ns augment_ns'
BILL = 'phase paths cells conflicts tests profile_ns augment_ns inner_nodes inner_pivots inner_ns inner_strict inner_complete'


def run(root,states,roots,previous,panel,mode,phase,data):
    ledger,fit = mode=='ledger',mode=='fit'
    replay = mode in ('ledger','check')
    path,stamp = root/(phase+'-cells.tsv'),root/(phase+'-times.tsv')
    cells = iter(records(path,CELL.split())) if ledger else Results(path,CELL,not fit)
    times = Results(stamp,TIME,False) if fit else iter(records(stamp,TIME.split()))
    summary = Results(root/('d10-'+phase+'.tsv'),SUMMARY,replay)
    proof = actions = None
    if phase=='finish':
        proof = Verify(root,data,mode)
        actions = Results(root/'d10-interventions.tsv',PAID,replay)
    soft = None
    stamps = Counter()
    stages = [previous.copy() for i in range(3)]
    for n,state in states.items():
        check(state.pending or not previous[n],'live retired address')
        if not previous[n]:
            continue
        parent = (n,*panel.keys[n])
        columns = {b:previous[n] for b in state.pending}
        groups = {a:t for a,t in roots.items() if a[0]==n and t.upper()}
        paths = {k:v for a,t in groups.items() for k,v in walk(a,'r',t)}
        check(paths and len(groups)==len({a[-1] for a in groups}),'unpaid or ambiguous group')
        tree = max(len(path) for a,path in paths)-1
        matrix,boxes = {},{}
        work = Counter(paths=len(paths))
        start = process_time_ns()
        if not ledger:
            model = state.model
            p,stack,need,ban,bank = model
            if soft is None:
                soft = Layers(297,{i:bank.proof.cols[i-1] for i in bank.copies})
            check([b for b,box in stack]==state.pending,'wrong pending boxes')
        for (a,path),node in paths.items():
            for j,b in enumerate(columns):
                key = *parent,b,a[-1],path
                k = (a,path),b
                if ledger:
                    r = next(cells)
                    aligned(r,KEY,key)
                    volume = int(r['volume'])
                    check(volume>=0,'wrong intersection mass')
                else:
                    narrow = intersect(model,stack[j][1],node,{},soft)
                    volume = 0
                    if narrow:
                        u,v,_,boxes[k] = narrow
                        volume = Factors(297,u,frozenset()).total
                    cells.add((*key,masks(u) if narrow else '-',masks(v) if narrow else '-',volume))
                matrix[k] = volume
                work.update(cells=1,conflicts=int(not volume))
        original = matrix.copy()
        def caps(values):
            return min(previous[n],bound(groups,columns,values,tree)[0])
        last = caps(matrix)
        excluded = set()
        spent = 0
        for step in range(1,1+(ROUNDS if proof else 0)):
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
                q = augment(n,p,paths[a,path],soft)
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
            check(after<=last<=before and (retired<len(order) or after==last),'changed estimate')
            actions.add((*parent,step,a[-1],path,len(order),tried,retired,before,after,last))
        for depth in sorted({0,min(2,tree),tree}):
            cost,edges,steps = bound(groups,columns,original,depth)
            coarse = min(previous[n],cost)
            final = min(previous[n],bound(groups,columns,matrix,depth)[0])
            check(final<=coarse,'weakened intersection')
            summary.add((phase,*parent,len(groups),len(paths),len(columns),depth,edges,steps,
                         previous[n],coarse,final))
            if depth==0:
                stages[0][n] = coarse
            if depth==tree:
                stages[1][n],stages[2][n] = coarse,final
                check(last==final<=coarse<=stages[0][n],'lost inner cut')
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
            print(n,phase,dict(work),'purchases',len(excluded),'lowered',last<previous[n],
                  'retired',not last,flush=True)
    if proof:
        stamps.update(proof.finish())
        actions.finish()
    summary.finish()
    if ledger:
        check(next(cells,None) is None,'unread intersection')
    else:
        cells.finish()
    if fit:
        times.finish()
    else:
        check(next(times,None) is None,'unread intersection charge')
    return stages,(phase,*(stamps[k] for k in BILL.split()[1:]))
