"""Lazy weighted deletions with ordinary stems counted by rational series."""
from collections import defaultdict
from functools import cache
from heapq import heappush,heappop
from itertools import product
from unittest.mock import patch
from optimal import check
from s32_intersect import Limit
from s33_excess import normalized
import s35_positive as old
from s35_positive import Assembly
from s36_orbit import twins,split_choices,divide
from s37_wide import Wide as Prior
from s38_series import multiply,Series,Block,Union


def layers(weights,allowance,meter,budget):
    """Append the next item or replace the last by its successor.

    The inverse removes the last item if the last two are consecutive,
    and otherwise decrements it. A singleton starts at sorted index zero.
    The heap key increases by weight then by the original column mask.
    """
    check(all(w>0 for w in weights),'positive weights')
    order=sorted(range(len(weights)),key=lambda i:(weights[i],i))
    queue=[(0,0,-1)]
    while queue:
        meter['peak']=max(meter['peak'],len(queue))
        amount,bits,j=heappop(queue)
        if allowance() is not None and amount>allowance():
            meter['blocked']+=1+len(queue)
            break
        meter['admitted']+=1
        if meter['admitted']>budget:raise Limit('weighted deletion budget')
        yield amount,tuple(i for i in range(len(weights)) if bits>>i&1)
        if j+1==len(order):continue
        r=order[j+1]
        new=bits|1<<r
        value=amount+weights[r]
        previous=order[j]
        for c,b in [(value,new)]+([(value-weights[previous],new^(1<<previous))] if j>=0 else []):
            if allowance() is not None and c>allowance():
                meter['blocked']+=1
            else:
                heappush(queue,(c,b,j+1))


class Wide(Prior):
    def vertex(self,m,junction,children):
        if m!=self.full:
            return super().vertex(m,junction,children)
        units = tuple(sorted(children))
        pairs = [(x,y)for x,y in self.cell.pairs if x in junction.units and y in junction.units]
        active = {x for p in pairs for x in p}
        ordinary = defaultdict(list)
        for x in units:
            if x not in active and len(children[x])==1:
                states,_ = next(iter(children[x]))
                ordinary[states].append(x)
        normal = max(ordinary.values(),key=len,default=[])[:len(units)-2]
        k = len(units)-len(normal)
        if not normal or k>self.exceptions or (len(units)<=self.degree and not self.force):
            return super().vertex(m,junction,children)
        if not self.force:
            flat = self.uniform(m,[children[x] for x in units],junction)
            if flat is not None:
                self.meter['vertices'] += 1
                return flat
        normal_set = set(normal)
        special = tuple(x for x in units if x not in normal_set)
        pool = twins(special,children,pairs)
        counts = tuple(map(len,pool))
        self.meter.update(vertices=1,wide=1,orbits=1,banned=len(pairs),ordinary=len(normal),
                          multiple=sum(len(v)>1 for v in children.values()),
                          labeled_subsets=(1<<k)-1,classes=len(pool))
        for key,z in [('peak_degree',len(units)),('exceptional',k),('largest',max(counts))]:
            self.meter[key] = max(self.meter[key],z)
        above = (2*self.full+1)^m
        avoid = {x|y for x,y in pairs}
        common,_ = next(iter(children[normal[0]]))
        self.meter['ambiguous'] += int(any(x.bit_count()>1 for x in common))
        debit = tuple(map(sum,zip(*(next(iter(children[x]))[1] for x in normal),strict=True)))
        assembly = Assembly(m,units,children,normal,self.meter)

        # Outside a partially resolved set of exceptional children,
        # every as yet unvisited child must still pay at least its
        # cheapest score at this column. At equality all connecting
        # edges must carry the fixed ancestor state.
        minima=[]
        forced=[]
        for g in pool:
            incoming=children[g[0]]
            minima.append([min(p[j] for z,p in incoming)for j in range(len(self.zero))])
            forced.append([not any(p[j]==minima[-1][j] and z[j]&a for z,p in incoming)
                           for j,a in enumerate(self.leaves[0])])

        @cache
        def exterior(nums):
            remain=tuple(a-b for a,b in zip(counts,nums,strict=True))
            self.meter['envelopes']+=1
            base=tuple(z+sum(n*c[j] for n,c in zip(remain,minima,strict=True))
                       for j,z in enumerate(debit))
            fixed=tuple(any(n and c[j]for n,c in zip(remain,forced,strict=True))
                        for j in range(len(base)))
            return base,fixed

        def possible(nums,used,left,right=None):
            base,fixed=exterior(nums)
            pay=0
            self.meter['bounds']+=1
            for j,weight in enumerate(self.weights):
                state=self.leaves[0][j]&left[0][j]
                x=left[1][j]+base[j]
                if right is not None:
                    state&=right[0][j]
                    x+=right[1][j]
                if not used:
                    state&=common[j]
                pay+=weight*max(self.minimum[j],x+int(fixed[j] or not state))
                if pay>self.cap:
                    self.meter['early' if right is not None else 'stems']+=1
                    return False
            return True

        base,fixed=exterior((0,)*len(counts))
        self.start=sum(w*max(lo,b+int(f or not (s&a))) for w,lo,b,f,s,a in
                       zip(self.weights,self.minimum,base,fixed,common,self.leaves[0],strict=True))
        if self.cap is None:self.cap=self.start if self.require else self.high
        self.meter['passes']+=1

        h=len(normal)
        @cache
        def visit(nums):
            self.meter['reduced_masks']+=1
            root=nums==counts
            bag=tuple(g[:n]for n,g in zip(nums,pool,strict=True))
            anchor=next(j for j,z in enumerate(nums)if z)
            rows={}

            def attach(profile,l,r,lo,ban,width,number):
                for p in range(min(2,h-lo)+1):
                    if p:profile=self.combine(profile,(common,self.zero))
                    if not possible(nums,lo+p,profile):return
                    if root and (not lo+p or (not p and ban)):continue
                    key=profile,bool(lo+p)
                    if key not in rows:rows[key]=Series(nums,h,self.meter,self.budget)
                    rows[key].put(l,r,p,width,number)

            if sum(nums)==1:
                for profile,child in children[pool[anchor][0]].items():
                    attach(profile,profile,None,0,False,1,[child.count])
            else:
                for x in product(*(range(int(j==anchor),v+1) for j,v in enumerate(nums))):
                    if x==nums:continue
                    y=tuple(n-q for n,q in zip(nums,x,strict=True))
                    width=split_choices(bag,x)
                    a,b=divide(bag,x,0)
                    c,d=sum(map(sum,a)),sum(map(sum,b))
                    self.meter['splits']+=1
                    self.meter['named_splits']+=width
                    for ((i,s),l),((j,z),r) in product(visit(x).items(),visit(y).items()):
                        lo=l.low+r.low
                        if lo>h or (not lo and c|d in avoid):continue
                        if self.early and not possible(nums,lo,i,j):continue
                        ban=not s and c|above in avoid or not z and d|above in avoid
                        number=multiply(l.poly,r.poly,h,self.meter)
                        attach(self.combine(i,j),l,r,lo,ban,width,number)
            for row in rows.values():row.finish()
            return rows

        final=visit(counts)
        visit.cache_clear()
        out={}
        for ((states,cost),used),tree in final.items():
            check(used,'missing ordinary forest')
            block=Block(assembly,tree,children,pool)
            if block.count:
                key=states,tuple(a+b for a,b in zip(cost,debit,strict=True))
                row=out.setdefault(key,Union(m))
                row.blocks.append(block)
                row.count+=block.count
        self.meter['outgoing']+=len(out)
        return out


class Excess(old.Excess):
    def __init__(self,ua,tips,marks=(),budget=1_000_000,degree=10,exceptions=16,
                 force=False,early=True,series=True,deletions=None):
        cols,indices=normalized(ua,tips)
        weights={x:len(v)for x,v in zip(cols,indices,strict=True)}
        def factory(*args):
            cls=Wide if series else Prior
            return cls(*args,weights=weights,require=True,early=early)
        def allowance():
            return self.score-self.floor if self.score is not None else None
        def stream(weights):
            return layers(weights,allowance,self.meter,budget if deletions is None else deletions)
        with patch.multiple(old,Wide=factory,layers=stream):
            super().__init__(ua,tips,marks,budget,len(cols),degree,exceptions,force)
