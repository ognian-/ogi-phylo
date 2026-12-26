"""Minimal simultaneous rule failures via private marker assignments."""
from collections import Counter
from functools import lru_cache,reduce
from hashlib import sha256
from itertools import product,combinations
from operator import and_
from pathlib import Path
import sys
from optimal import check
from s32_separator_cases import data
from s34_separator_min import schedules
from s35_separator_census import queries,locks
from s36_adjacent import accessible,resolve
from s37_hierarchy import Hierarchy
from s37_separator_trials import bits
from t29_live_open import save


class Test:
    def __init__(self,z):
        self.z=z
        self.plans=list(z.witnesses())
        domains={}
        for m in range(1,1<<z.n):
            hit=sum(1<<j for j,(_,_,v)in enumerate(self.plans)if accessible(v,m))
            if hit:domains[m]=hit
        self.rules=[]
        self.ids=[]
        owners=Counter()
        for a,b,u in queries(domains):
            hit=domains[a]&domains[b]&domains[u]
            if not hit:continue
            i=len(self.rules)
            self.rules.append((a,b,u))
            self.ids.append(hit)
            for x in (a,b,u):owners[x]|=1<<i
        self.all=(1<<len(self.rules))-1
        # A conflicting pair of clades already gives a two-rule
        # failure. Every remaining joint display is a refinement.
        good={}
        for x in domains:
            bad=0
            for y,q in owners.items():
                if x&y and x&~y and y&~x:bad|=q
            good[x]=self.all^bad
        self.tails=[(good[x]&good[y]&good[u])&(-2<<j)
                    for j,(x,y,u)in enumerate(self.rules)]
        grant=[0]*len(self.plans)
        for i,mask in enumerate(self.ids):
            for j in bits(mask):grant[j]|=1<<i
        @lru_cache(maxsize=16384)
        def union(t,negate):
            v=0
            for j in bits(t):v|=grant[j]^negate
            return v
        self.union=union

    def active(self,symbols):
        cond=locks(self.z,symbols)
        return sum(1<<j for j,(s,_,_)in enumerate(self.plans) if all(
            (e not in cond['present'] or v>=0) and (e not in cond['absent'] or v<0)
            for e,v in zip(self.z.edge[1:],s,strict=True)))

    def search(self,active,k,steps):
        def visit(prefix,live,private,tail):
            # Private assignments satisfy all but one earlier rule.
            # The next rule must preserve at least one per exception,
            # and must itself exclude at least one live assignment.
            last=len(prefix)==k-1
            keep=tail&self.union(live,self.all)
            if not keep:return
            common=self.union(live,0)
            keep&=~common if last else common
            for group in private:
                if not keep:return
                keep&=self.union(group,0)
            steps[len(prefix)]+=keep.bit_count()
            for i in bits(keep):
                if last:
                    yield prefix+(i,)
                else:
                    q=self.ids[i]
                    rest=tuple(r&q for r in private)+(live&~q,)
                    yield from visit(prefix+(i,),live&q,rest,keep&self.tails[i])
        if active.bit_count()>=k:
            yield from visit((),active,(),self.all)

    def verify(self,active,group,symbols):
        cond=locks(self.z,symbols)
        demands=tuple(self.rules[i]for i in group)
        rows=[]
        for omit in (-1,*range(len(group))):
            selected=[i for j,i in enumerate(group)if j!=omit]
            assignments=reduce(and_,(self.ids[i]for i in selected),active)
            need=sorted({x for i in selected for x in self.rules[i]})
            count,visits=self.z.joint(need,**cond)
            naive=sum(resolve(self.z.n,(*need,*self.plans[j][2]))for j in bits(assignments))
            check(naive>=count and bool(count)==bool(assignments)==(omit>=0),'wrong assignment')
            rows.append((omit,count,assignments.bit_count(),naive,visits))
        return demands,rows


def kind(demands):
    parents={u for a,b,u in demands}
    forks=sum(x in parents and y in parents for x,y,u in demands)
    links=sum((x in parents)+(y in parents)for x,y,u in demands)
    return ('siblings' if forks else 'chain') if links==len(demands)-1 else (
           'separate' if not links else 'disconnected')


def run(dest,lo,hi,k=5):
    totals=[]
    details=[]
    evidence=[]
    for n in range(lo,hi+1):
        for idx,(parents,extra)in enumerate(schedules(n)):
            z=Hierarchy(data(parents,extras=extra))
            test=Test(z)
            for pattern in product('?+-',repeat=len(z.marks)):
                symbols=''.join(pattern)
                active=test.active(symbols)
                steps=Counter()
                outcomes=Counter()
                digest=sha256()
                for group in test.search(active,k,steps):
                    shape=kind([test.rules[i]for i in group])
                    digest.update((str(group)+'\n').encode())
                    outcomes[shape]+=1
                    if outcomes[shape]==1 or outcomes[shape]%257==0:
                        demands,checked=test.verify(active,group,symbols)
                        stamp=len(details)
                        details.append(dict(id=stamp,n=n,idx=idx,lock=symbols or '.',kind=shape,
                                  rows='/'.join(z.rows),rules=','.join('%x/%x'%r[:2]for r in demands),
                                  size=z.joint((),**locks(z,symbols))[0]))
                        evidence.extend(dict(id=stamp,omit=j,names=c,assignments=p,raw=r,visits=v)
                                        for j,c,p,r,v in checked)
                totals.append(dict(n=n,idx=idx,lock=symbols or '.',rules=len(test.rules),plans=active.bit_count(),
                                  **{'level'+str(i+1):steps[i]for i in range(k)},
                                  **{h:outcomes[h]for h in ('siblings','chain','disconnected','separate')},
                                  stamp=digest.hexdigest()))
                check(steps[k-1]==sum(outcomes.values()),'lost obstruction')
            test.union.cache_clear()
        print('finished',n,len(totals),sum(v['level'+str(k)]for v in totals),len(details),flush=True)
        save(dest/f's38-failures-{k}.tsv',totals)
        if details:
            save(dest/f's38-examples-{k}.tsv',details)
            save(dest/f's38-deletions-{k}.tsv',evidence)


if __name__=='__main__':
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    run(dest,*map(int,sys.argv[2:]))
