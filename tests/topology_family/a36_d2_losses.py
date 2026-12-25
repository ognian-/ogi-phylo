"""Reopen the four binary site conditions on every chosen loss in box 91.

At a fixed completion of slot 11, adding a loss can force further distal
edges. These contribute receiver conflicts and no additional lost grant.
"""
from collections import Counter
from functools import lru_cache
from itertools import combinations
from pathlib import Path
import sys
from a15_d2_report import table
from a24_d2_verify import packed
from a27_joint_edges import Oracle,compatible
from a34_d2_conflicts import Losses
from a35_d2 import check,records
from a35_d2_proofs import closure,implications
from a35_d2_branches import Branches,flag_of
from a35_d2_report import prior

A35='larch3-A35-B35.uaa3dHT0/d2'
ARMS=('u11','v11','j00','k00')


def readings(p,flag,signature,yes,no):
    full=(1<<(p.n+1))-1
    for bit in range(1+flag):
        marks=[]
        have,absent=set(yes),set(no)
        for j,(axis,code)in enumerate(zip(p.axes,signature,strict=True)):
            x,y=axis['mark'][1:]
            if not j:
                check((x|y)^full==1<<11,'unknown ambiguity')
                if bit:x|=1<<11
                else:y|=1<<11
            check(not x&y and x|y==full,'incomplete projection')
            split=y if x>>p.n else x
            if code==1:have.add(split)
            if code>1:absent.add(split)
            if code in (0,2):marks.append((x,y))
        yield bit,frozenset(have),frozenset(absent),tuple(marks)


def make_loss_table(data,p,keys):
    original=Losses(data,[])
    universe=set(original.splits)
    for flag,trigger,yes,no,code in keys:
        for bit,have,_,_ in readings(p,flag,code,yes,no):
            universe.update(have)
    base=universe.copy()
    for bit,_,_,marks in readings(p,1,(0,)*4,(),()):
        reached=base.copy()
        agenda=list(reached)
        while agenda:
            x=agenda.pop()
            for a,b in marks:
                for choice in implications(p.n,x,a,b,False):
                    agenda.extend(choice-reached)
                    reached.update(choice)
        universe.update(reached)
    table=Losses(data,sorted(universe))
    check(table.real==original.real,'synthetic probe changed a real loss')
    return table


@lru_cache(maxsize=150000)
def direct(graph):
    if not graph:return 0
    return 1+min(direct(frozenset(e for e in graph if v not in e))for v in max(graph))


class Propagate:
    def __init__(self,data,p,keys):
        self.p=p
        self.losses=losses=make_loss_table(data,p,keys)
        all_={**losses.real,0:[(0,(frozenset().union(*losses.graph.values()),set()),set())]}
        self.oracle=oracle=Oracle(all_)
        self.incidence={e:1<<j for j,e in enumerate(sorted(set().union(*losses.graph.values(),
                 *(s for actions in losses.real.values()for x,sides,m in actions for s in sides))))}
        self.id={v:1<<j for j,v in enumerate(sorted({a for q in losses.real.values()
                                                    for x,s,m in q for a in m}))}
        self.bits={x:sum(self.incidence[e] for e in g)for x,g in losses.graph.items()}
        for s,choices in losses.real.items():
            for (x,pairs,must),(_,mask,forced)in zip(choices,oracle.packed[s],strict=True):
                check(mask==sum(self.incidence[e]for e in set().union(*pairs))and
                      forced==sum(self.id[v]for v in must),'receiver indexing')
        print('losses',len(losses.graph),len(self.incidence),len(self.id),flush=True)

    def pay(self,cuts,forced,graph):
        for x in cuts:graph|=self.bits[x]
        for j,e in enumerate(self.oracle.forced):
            if forced>>j&1:graph&=~e
        return forced.bit_count()+self.oracle.cover(graph)

    def compute(self,question,limit):
        flag,trigger,yes,no,code=question
        p=self.p
        stats=Counter()
        old=limit
        best=limit
        for bit,have,absent,marks in readings(p,flag,code,yes,no):
            for seed in closure(p.n,have,absent,marks,False):
                stats['seeds']+=1
                def allowed(x):
                    return x not in absent and all(compatible(x,y)for y in seed)
                offers=[[z for z in actions if allowed(z[0])]for s,actions in
                        sorted(self.oracle.packed.items())if s]
                offers=[options for options in offers if options]
                def visit(start,used,graph,forced):
                    nonlocal old,best
                    stats['subsets']+=1
                    n=len(used)+2*trigger
                    due=self.pay(seed,forced,graph)-n
                    old=min(old,max(0,due))
                    if due<best:
                        stats['reopened']+=1
                        # All four projections retain this SAME bit. Full
                        # closure revisits requirements created by losses.
                        extensions=closure(p.n,seed|frozenset(used),absent,marks,False)
                        if not extensions:stats['infeasible']+=1
                        for cuts in extensions:
                            stats['completions']+=1
                            stats['forced']+=len(cuts-seed-set(used))
                            paid=self.pay(cuts,forced,graph)-n
                            check(paid>=due,'lost original conflicts')
                            stats['stronger']+=paid>due
                            best=min(best,max(0,paid))
                    for j in range(start,len(offers)):
                        for x,e,t in offers[j]:
                            if all(compatible(x,y)for y in used):
                                visit(j+1,used+(x,),graph|e,forced|t)
                visit(0,(),0,0)
        check(best>=old,'lost earlier charge')
        return old,best,stats

    def audit(self,question,limit):
        # Reverse the losses and keep only their basic compatibility
        # while descending. Close all scores AFTER choosing the losses.
        flag,trigger,yes,no,code=question
        best=limit
        for bit,have,absent,marks in readings(self.p,flag,code,yes,no):
            def ok(x,y):return x&y in (0,x,y)
            if have&absent or any(not ok(x,y)for x,y in combinations(have,2)):continue
            menu=[[v for v in group if v[0]not in absent and all(ok(v[0],x)for x in have)]
                  for k,group in sorted(self.losses.real.items(),reverse=True)]
            menu=[z for z in menu if z]
            def visit(start,cuts,spent,extra,forced):
                nonlocal best
                if best==0:return
                def price(choices):
                    edges=extra.union(*(self.losses.graph[y]for y in choices))
                    return len(forced)+direct(frozenset(e for e in edges if forced.isdisjoint(e)))-spent
                rough=price(cuts)
                if rough<best:
                    for final in closure(self.p.n,cuts,absent,marks,True):
                        best=min(best,max(0,price(final)))
                if rough-len(menu)+start>=best:return
                for j in range(start,len(menu)):
                    for x,events,must in menu[j]:
                        if all(ok(x,y)for y in cuts):
                            visit(j+1,cuts|{x},spent+1,extra.union(*events),forced|must)
            visit(0,have,2*trigger,frozenset(),frozenset())
        return best


def setup(data,out,arms):
    folder=data/A35
    ledger,old=prior(data,out)
    branches=Branches(ledger)
    for step,arm in enumerate(arms,1):
        parent=folder/f'charts/91-{arm}-1'
        branches.prepare(step,arm,1,11,packed(parent.with_suffix('.json')),
                         packed(parent.with_name(parent.name+'-free.json')))
    branches.proofs.solve()
    wanted={}
    for step,arm in enumerate(arms,1):
        cap=1 if arm[0]in'uv'else 2
        for row in branches.rows[step]:
            leaf,side,trigger,u,price,i,j,r,z,matches,v=row
            old=0 if trigger else 2 if 1 in (i,r)else int(j==1)
            if old+price>=cap or any(branches.proofs.charges[q]for q in matches):continue
            if branches.proofs.charges[z]+price<cap:
                wanted[z]=max(wanted.get(z,0),cap-price)
    return ledger,branches,wanted


def measure(data,out,arms,audit=False):
    _,branches,wanted=setup(data,out,arms)
    index={j:k for k,j in branches.proofs.index.items()if j in wanted}
    engine=Propagate(data,branches.proofs.p,index.values())
    result=[]
    labels='seeds subsets reopened infeasible completions forced stronger'
    numbering=sorted(engine.losses.graph)
    if audit:
        receipts=list(records(out/'d2-loss.tsv'))
        old={int(q['id']):q for q in receipts}
        check(len(old)==len(receipts) and
              [(int(r['bit']),int(r['split'],16)) for r in records(out/'d2-labels.tsv')]==list(enumerate(numbering)),
              'ambiguous debit identity')
    for z,question in sorted(index.items()):
        flag,trigger,yes,no,code=question
        h=wanted[z]
        prev=branches.proofs.charges[z]
        if audit:
            bound=engine.audit(question,h)
            expected=old.pop(z)
            mask=int(expected['required'],16)
            missing=expected['absent']
            names=() if missing=='-' else tuple(int(v,16) for v in missing.split(','))
            check(0<=mask<1<<len(numbering) and
                  {v for j,v in enumerate(numbering) if mask>>j&1}==set(yes) and
                  set(names)==set(no) and len(names)==len(no) and
                  tuple(map(int,expected['marks']))==tuple(code) and
                  (flag,trigger)==(int(expected['flag']),int(expected['trigger'])),
                  'wrong receiver conditions')
            check((prev,h,bound)==tuple(int(expected[k])for k in ('old','limit','debit')),
                  'fresh loss replay disagrees')
        else:
            before,bound,stats=engine.compute(question,h)
            check(prev==before,'baseline differs')
            result.append((z,flag,trigger,hex(sum(1<<j for j,x in enumerate(sorted(engine.losses.graph))
                            if x in yes)),','.join(map(hex,no))or'-',''.join(map(str,code)),h,before,bound,
                           *(stats[k]for k in labels.split())))
        if z%500<3:print('losses',z,len(index),flush=True)
    if audit:check(not old,'unused debit')
    else:
        table(out/'d2-loss.tsv','id flag trigger required absent marks limit old debit '+labels,result)
        table(out/'d2-labels.tsv','bit split',[(j,hex(x))for j,x in enumerate(sorted(engine.losses.graph))])
        print('improved',len(index),sum(t[8]>t[7]for t in result),flush=True)


if __name__=='__main__':
    data,out=map(Path,sys.argv[1:3])
    measure(data,out,ARMS,sys.argv[3]=='check')
