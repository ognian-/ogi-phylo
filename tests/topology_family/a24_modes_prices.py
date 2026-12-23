"""Price the complete +1 quartet bank and stronger debits on A23 regions.
Only integer-verified dual supports are exclusions. Repricing keeps all
previously bought rows, adds any missed pair and separates the new bank.
"""
from argparse import ArgumentParser
from collections import defaultdict
from itertools import combinations
from pathlib import Path
import numpy as np

from a19_repack import check, pin, records, table
from a19_repack_branch import ledger
from a19_repack_check import verify
from a19_repack_rows import Bank, CAP, parse_terms, terms
from a20_coherence import literal
from a20_crossprice import Atlas
from a20_separate import UNIT, cut, primal, verify_primal
from a21_forecast_oracle import Domain, decode, encode
from a21_modes import digest
from a22_forecast import jobs, atlas
from a22_modes import location
from a24_modes_inputs import A23, REPORT
from a24_modes import BASE, INPUTS

HEADER=BASE+' stage rounds pivots numerator denominator strict packing rows witness'
PANEL=BASE+' stage offers licensed added_pairs paid strict rounds pivots initial_accepted pair_free weak_edge clique3'


def joint(model,events):
    # Independent Python backtracking over surviving bit-coded options.
    choices = sorted((model.live(t) for t in events),key=len)
    def extend(depth,bad):
        if depth==len(choices):
            return True
        return any(extend(depth+1,bad|model.atlas.kills(x))
                   for x in choices[depth] if not x&bad)
    return extend(0,0)


def license(model,item):
    d,*q=item
    check(tuple(sorted(set(q)))==tuple(q) and set(q)<=model.space.keys() and 1<=d<len(q)<=4,'bad projection')
    if len(q)==2:
        check(model.atlas.conflict(model.cond,*q),'unlicensed pair')
    elif len(q)==3 and d==1:
        literal(model.atlas,model.cond,q)
    else:
        check(not any(joint(model,v) for v in combinations(q,len(q)-d+1)),'overcharged intersection')
        if d==1:
            check(all(joint(model,v) for v in combinations(q,len(q)-1)), 'inherited smaller contradiction')


def inequality(model,item):
    d,*q=item
    lhs,b=cut(model.atlas,q)
    return lhs,b-(len(q)-1)+d


def residual(gap,item):
    return item[0]*UNIT-sum(gap[i] for i in item[1:])


class Offered:
    """Integer, vectorized separation. Zero padding has no event identity."""
    def __init__(self,offers,space):
        self.items=sorted(offers)
        self.index={j:i+1 for i,j in enumerate(space)}
        self.rows=np.zeros((len(offers),4),dtype=np.int32)
        self.rhs=np.empty(len(offers),dtype=np.int64)
        for i,q in enumerate(self.items):
            self.rhs[i]=q[0]*UNIT
            self.rows[i,:len(q)-1]=[self.index[j] for j in q[1:]]
    def values(self,gap):
        values=np.array([0,*[gap[j] for j in self.index]],dtype=np.int64)
        check(values.min()>=0 and values.max()<10**16,'unexpected row size')
        return self.rhs-values[self.rows].sum(axis=1)
    def select(self,gap):
        v=self.values(gap)
        chosen=np.flatnonzero(v>0)
        if len(chosen)>768:
            chosen=chosen[np.argsort(-v[chosen],kind='stable')[:768]]
        return [self.items[i] for i in chosen]


def fit(model,key,candidates,old,initial):
    from a19_repack_fit import Fit
    bank=Fit(model.bank,'trees')
    ordered=old.copy()
    if old:
        bank.add([inequality(model,q) for q in old])
    point=initial
    while True:
        gap=model.gaps(point)
        extra=candidates.select(gap)
        if bank.calls:
            pairs,_=model.separate(point)
            extra.extend((1,*q) for q in pairs)
        check(extra and not set(extra).intersection(ordered),'no new separation')
        bank.add([inequality(model,q) for q in extra])
        ordered.extend(extra)
        num,den,w=bank.fit(model.cond)
        strict=num>CAP*den
        witness='-' if strict else primal(model.bank,model.cond,bank.point,bank.rows)
        if strict:
            break
        check(witness!='-','ambiguous endpoint')
        point=parse_terms(witness)
        spare=model.gaps(point)
        if not candidates.select(spare) and not model.separate(point)[0]:
            break
    row=(*key,bank.calls,bank.pivots,num,den,int(strict),terms(w),encode(ordered),witness)
    return dict(zip(HEADER.split(),map(str,row),strict=True))


def audit(model,key,offers,old,candidates,row):
    check(list(row.values())[:7]==list(map(str,key)),'foreign region')
    actual=decode(row['rows'])
    check(actual[:len(old)]==old and all(v in offers or
          (len(v)==3 and v[0]==1 and v[1]<v[2] and set(v[1:])<=model.space.keys()) for v in actual[len(old):]),
          'unoffered fit term')
    cuts=[inequality(model,v) for v in actual]
    paid=set()
    for i in parse_terms(row['packing']):
        j=i-len(model.bank.rows)
        if j>=0:
            check(j<len(actual),'bad support id')
            v=actual[j]
            license(model,v)
            if v in offers:
                paid.add(v)
    closed=verify(model.bank,model.cond,row,len(model.bank.rows),cuts)
    if closed:
        check(paid and row['witness']=='-','unattributed strict result')
    else:
        point=verify_primal(model.bank,model.cond,row['witness'],cuts)
        gap=model.gaps(point)
        check(not candidates.select(gap) and not model.separate(point)[0],
              'missing charge or pair')
    return closed,paid,len(set(actual)&offers),len(set(actual)-set(old)-offers)


def task(item):
    root,r,region,proof,cached=item
    addr=[r[k] for k in BASE.split()]
    n=int(r['case'])
    path=root/'charges'/f'{n}.tsv'
    pin(path,proof['digest'])
    full={tuple(map(int,line.split())) for line in path.read_text().splitlines()}
    if not full:
        check(cached is None or not cached,'unexpected empty-case fit')
        return [],[(*addr,'none',0,0,0,'-',0,0,0,1,0,0,0)]
    model=Domain(atlas(),region)
    old=[(1,*q) for q in decode(r['clauses'])]
    point=verify_primal(model.bank,model.cond,r['witness'],[inequality(model,v) for v in old])
    gap=model.gaps(point)
    candidates=Offered(full,model.space)
    check(np.all(candidates.values(gap)>0),'candidate has no positive deficit')
    weak={q for q in full if q[0]==1}
    clique={q for q in full if len(q)-1==q[0]+1}
    cases,prices=[],[]
    if cached is not None:
        source=iter(cached)
    for stage,offers in (('quartet',weak),('clique',clique),('all',full)):
        if not offers or stage=='all' and (full==weak or full==clique):
            continue
        key=(*addr,stage)
        bank=candidates if offers is full else Offered(offers,model.space)
        row=fit(model,key,bank,old,point) if cached is None else next(source)
        strict,paid,used,pairs=audit(model,key,offers,old,bank,row)
        prices.append(tuple(row.values()))
        types=[0,0,0]
        for q in paid:
            if len(q)==5 and q[0]==2:
                conflicts={p for p in combinations(q[1:],2) if model.disjoint(*p)}
                triangle=any(set(combinations(t,2))<=conflicts for t in combinations(q[1:],3))
                types[2 if triangle else int(bool(conflicts))]+=1
        cases.append((*key,len(offers),used,pairs,encode(sorted(paid)),int(strict),row['rounds'],row['pivots'],0,*types))
        if strict:
            break
    if cached is not None:
        check(next(source,None) is None,'unconsumed fits')
    return prices,cases


def main(data,root,workers,generate):
    old=data/A23
    pin(old/'modes/report.sha256',REPORT)
    pin(root/'inputs.tsv',INPUTS)
    current=ledger(old/'proof',14)
    problem=Atlas(Bank(data))
    cache=defaultdict(list)
    if not generate:
        for r in records(data/'larch3-A24-B24.zSsgzIxi/modes/prices.tsv',HEADER.split()):
            check(1<=int(r['case'])<=80,'wrong case number')
            cache[int(r['case'])].append(r)
    tasks=[]
    for r,p in zip(records(root/'inputs.tsv'),records(root/'exact.tsv'),strict=True):
        check([r[k] for k in BASE.split()]==[p[k] for k in BASE.split()],'wrong case')
        tasks.append((root,r,current[location(r)],p,None if generate else cache[int(r['case'])]))
    prices,cases,excluded=[],[],[]
    for i,(new,result) in enumerate(jobs(problem,task,tasks,workers),1):
        prices.extend(new)
        cases.extend(result)
        if result[-1][11]:
            excluded.append(result[-1][3:6])
        if i%4==0:
            print(i,'cases',len(prices),'models',len(excluded),'excluded',flush=True)
    check(len(tasks)==80 and len(excluded)==len(set(excluded)),'invalid panel')
    table(root/'prices.tsv',HEADER,prices)
    table(root/'d10-modes-closures.tsv',PANEL,cases)
    table(root/'excluded.tsv','box piece path',sorted(excluded))
    print('exclusions',len(excluded),digest(root/'excluded.tsv'))


if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('data',type=Path)
    p.add_argument('root',type=Path)
    p.add_argument('--workers',type=int,default=1)
    p.add_argument('--generate',action='store_true')
    main(**vars(p.parse_args()))
