"""Reopen heavy parents with integer excesses and shared physical clade choices.

The ordinary branch ledger retains only projected inequalities. Here one
topology has to realize its site bounds and all purchased grants together.
The search can split a display or an auxiliary grant as well as a site.
"""
from argparse import ArgumentParser
from collections import Counter
from math import floor, inf
from pathlib import Path

from a19_repack import check,table
from a19_repack_rows import CAP,DEN,parse_terms,terms
from a27_events import coupling
from a27_soft import Layers,strengthen
from a27_modes_base import current
from a28_cut_branch import Memory,stream

# Exploratory selection, after observing the first 119 paired trials and
# the first 32 branches. Each search begins at the original parent.
MAIN = (502,1844,1694,1737,1329,1475,586,147,41,233,1981,160)
PROOF = 'rank box piece path branch variable cut pivots price dual'
RESULT = 'rank box piece path grants marks columns extra budget nodes pivots splits displays weak pending strict'


class Proposer:
    def __init__(self,prob,cost):
        import highspy
        h = self.h = highspy.Highs()
        self.ok = highspy.HighsStatus.kOk
        self.optimal = highspy.HighsModelStatus.kOptimal
        for key,val in (('output_flag',False),('threads',1),('parallel','off'),('solver','simplex')):
            check(h.setOptionValue(key,val)==self.ok,key)
        self.n = n = len(prob.bounds)
        # One penalized artificial variable ensures a returned price even
        # on an impossible branch. The auditor imposes all rows exactly.
        check(h.addCols(n+1,cost+[4096],[a for a,b in prob.bounds]+[0],
                        [b for a,b in prob.bounds]+[inf],0,[],[],[])==self.ok,'columns')
        start,cols,values,rhs = [],[],[],[]
        for body,r in prob.rows:
            start.append(len(cols))
            for j,a in body:
                cols.append(j)
                values.append(a)
            cols.append(n)
            values.append(1)
            rhs.append(r)
        check(h.addRows(len(start),rhs,[inf]*len(start),len(cols),start,cols,values)==self.ok,'rows')
        self.box = prob.bounds

    def solve(self,box):
        h = self.h
        for j in range(self.n):
            if box[j]!=self.box[j]:
                check(h.changeColBounds(j,*box[j])==self.ok,'bounds')
        self.box = box
        check(h.run()==self.ok and h.getModelStatus()==self.optimal,'no proposal')
        sol = h.getSolution()
        return (sol.col_value[:self.n],h.getInfo().simplex_iteration_count,
                {k:round(p*DEN) for k,p in enumerate(sol.row_dual) if round(p*DEN)>0})


def prove(base,cost,rows,box,dual):
    """Minimize the exact affine Lagrangian over the current product box."""
    value = DEN*base
    residual = [DEN*w for w in cost]
    for k,p in dual.items():
        check(0<=k<len(rows) and 0<p<=10**18,'bad weight')
        body,rhs = rows[k]
        value += p*rhs
        for j,a in body:
            residual[j] -= p*a
    return value+sum(min(c*lo,c*hi) for c,(lo,hi) in zip(residual,box,strict=True))


def choice(sol,box,ids,prior,marks):
    options = []
    for j,x in enumerate(sol):
        k = floor(x)
        l,r = x-k,1+k-x
        if min(l,r)<1.e-7 or not box[j][0]<=k<box[j][1]:
            continue
        i = ids.get(j)
        left = round(l*DEN)*prior.cost.get((i,'L'),prior.mean)
        right = round(r*DEN)*prior.cost.get((i,'R'),prior.mean)
        options.append((2 if i is not None else int(j in marks),
                        10*min(left,right)+max(left,right),j,k))
    return max(options)[-2:] if options else (-1,0)


def visit(n,s,model,prior,extra,budget,fit,io,*,terminal=None):
    s.setup(n)
    if fit:
        prob,events = coupling(s)
    else:
        from a28_tight import verify_rows
        prob,events = verify_rows(s)
    strengthen(prob,model,s.b,s.c.need)
    site = dict(enumerate(s.b.copies))
    inv = {i:j for j,i in site.items()}
    for body,rhs in extra:
        prob.rows.append((tuple((inv[i],c) for i,c in body),rhs))
    marks = set(prob.bits.values())
    cost = [s.b.copies.get(site.get(j),0) for j in range(len(prob.bounds))]
    if fit:
        solver = Proposer(prob,cost)
    todo = [('0',prob.bounds)]
    stats = Counter()
    while todo and stats['nodes']<budget:
        path,box = todo.pop()
        head = (n,*s.k,path)
        if fit:
            x,pivots,dual = solver.solve(box)
            value = prove(s.b.base,cost,prob.rows,box,dual)
            j,k = (-1,0) if value>CAP*DEN else choice(x,box,site,prior,marks)
            io.writerow((*head,j,k,pivots,value,terms(dual)))
        else:
            row = next(io)
            check(tuple(row.values())[:5]==tuple(map(str,head)),'foreign branch')
            j,k,pivots,value = (int(row[q]) for q in ('variable','cut','pivots','price'))
            dual = parse_terms(row['dual'])
            check(value==prove(s.b.base,cost,prob.rows,box,dual),'incorrect exact dual')
        check(pivots>=0,'bad pivots')
        stats['pivots'] += pivots
        stats['nodes'] += 1
        if value>CAP*DEN:
            check((j,k)==(-1,0),'split after exclusion')
        elif j<0:
            check((j,k)==(-1,0),'orphan cut')
            if terminal is not None:
                terminal(prob,box,site,x if fit else None)
            stats['weak'] += 1
            break
        else:
            check(j<len(box) and box[j][0]<=k<box[j][1],'unlicensed split')
            lo,hi = box[j]
            left,right = box.copy(),box.copy()
            left[j] = lo,k
            right[j] = k+1,hi
            todo.extend(((path+'R',right),(path+'L',left)))
            stats['splits'] += 1
            stats['displays'] += j in marks
    return (n,*s.k,events,len(marks),len(cost),len(extra),budget,
            *(stats[k] for k in ('nodes','pivots','splits','displays','weak')),
            len(todo),int(not todo and not stats['weak']))


def main(run,data,fit):
    work = run/'display'
    work.mkdir(exist_ok=True)
    s = current(work,data)
    if not fit:
        from a28_tight import install
        install(s.b)
    model = Layers(s.b.proof.n,{i:s.b.proof.cols[i-1] for i in s.b.copies})
    prior = Memory(run/'first/memory.tsv',None)
    output = stream(work/'prices.tsv',PROOF,fit)
    results = []
    for n in MAIN:
        row = visit(n,s,model,prior,[],255,fit,output)
        print(*row,flush=True)
        results.append(row)
    if not fit:
        check(next(output,None) is None,'unread display proof')
    table(work/'d10-cuts-display.tsv',RESULT,results)


if __name__=='__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('run',type=Path)
    p.add_argument('data',type=Path)
    p.add_argument('--fit',action='store_true')
    a = p.parse_args()
    main(a.run,a.data,a.fit)
