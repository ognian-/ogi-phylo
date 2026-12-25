"""Prune exceptional-child products using necessary completion charges.

The signed orbit index and the exact reconstruction of ordinary forests
are unchanged. Only the junction with a fixed exterior uses this bound.
"""
from collections import defaultdict, Counter
from functools import cache
from itertools import product
from math import prod
from unittest.mock import patch
from optimal import check
from s33_excess import Entry,normalized
import s35_positive as old
from s35_positive import Assembly,Block,Union
from s36_orbit import Row,Top,twins,split_choices,divide
from s36_orbit import Wide as Prior
from s32_intersect import Limit


class Wide(Prior):
    def __init__(self,n,cell,cols,meter,budget,degree=10,exceptions=12,force=False,
                 *,weights=None,ceiling=None,require=False,early=True):
        super().__init__(n,cell,cols,meter,budget,degree,exceptions,force)
        self.weights=tuple(weights[c] for c in cols) if weights else (1,)*len(cols)
        self.minimum=tuple(len(set(c))-1+int(require) for c in cols)
        self.high=sum(w*(len(c)-max(Counter(c).values())) for w,c in zip(self.weights,cols,strict=True))
        self.require,self.early,self.cap=require,early,ceiling
        self.start=None

    def solve(self):
        live={1<<j:{(self.leaves[j+1],self.zero):Entry(1<<j,1,[])}
              for j in range(self.full.bit_length())}
        for m,junction in zip(sorted(self.cell.required),self.cell.plan,strict=True):
            kids={v:live.pop(v) for v in junction.units if not v&(self.full+1)}
            check(sum(kids)==m,'bad required clade')
            if m!=self.full:
                live[m]=self.vertex(m,junction,kids)
                check(sum(x.count for x in live[m].values())==
                      junction.count*prod(sum(x.count for x in v.values())for v in kids.values()),
                      'lost internal mass')
                continue
            check(not live,'root completeness')
            while True:
                answer=[]
                for key,row in self.vertex(m,junction,kids).items():
                    value=self.combine(key,(self.leaves[0],self.zero))[1]
                    if any(x<lo for x,lo in zip(value,self.minimum,strict=True)):continue
                    if self.cap is None or sum(w*x for w,x in zip(self.weights,value,strict=True))<=self.cap:
                        answer.append((value,row))
                if answer or not self.require or self.cap is None or self.cap>=self.high:
                    check(sum(t.count for v,t in answer)<=self.cell.count,'duplicate names')
                    yield from answer
                    return
                self.cap=min(self.high,self.cap+max(1,self.cap-self.start))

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

        @cache
        def visit(nums):
            self.meter['reduced_masks'] += 1
            root = nums==counts
            bag = tuple(g[:n] for n,g in zip(nums,pool,strict=True))
            anchor = next(j for j,z in enumerate(nums) if z)
            rows = {}
            def attach(profile,l,r,u,v,ban,width,mass):
                for p in range(min(2,len(normal)-u)+1):
                    if p:
                        profile = self.combine(profile,(common,self.zero))
                    if not possible(nums,u+p,profile):
                        return
                    if root and (not u+p or (not p and ban)):
                        continue
                    key = profile,u+p,v+(p==2)
                    if key not in rows:
                        rows[key] = Row(nums)
                    rows[key].put(l,r,p,width,width*mass)
                    self.meter['productions'] += 1
                    if self.meter['productions']>self.budget:
                        raise Limit('class production budget')
            if sum(nums)==1:
                for profile,child in children[pool[anchor][0]].items():
                    attach(profile,profile,None,0,0,False,1,child.count)
                return rows
            for x in product(*(range(int(j==anchor),v+1) for j,v in enumerate(nums))):
                if x==nums:
                    continue
                y = tuple(n-q for n,q in zip(nums,x,strict=True))
                width = split_choices(bag,x)
                a,b = divide(bag,x,0)
                c,d = sum(map(sum,a)),sum(map(sum,b))
                self.meter['splits'] += 1
                self.meter['named_splits'] += width
                for ((i,s,t),l),((j,z,w),r) in product(visit(x).items(),visit(y).items()):
                    if s+z>len(normal) or (not s+z and c|d in avoid):
                        continue
                    if self.early and not possible(nums,s+z,i,j):
                        continue
                    ban = not s and c|above in avoid or not z and d|above in avoid
                    attach(self.combine(i,j),l,r,s+z,t+w,ban,width,l.count*r.count)
            return rows

        final = visit(counts)
        visit.cache_clear()
        out = {}
        for ((states,cost),u,v),tree in final.items():
            block = Block(assembly,Top(tree,children,pool),u,v)
            if block.count:
                key = states,tuple(a+b for a,b in zip(cost,debit,strict=True))
                row = out.setdefault(key,Union(m))
                row.blocks.append(block)
                row.count += block.count
        self.meter['outgoing'] += len(out)
        return out


class Excess(old.Excess):
    def __init__(self,ua,tips,marks=(),budget=1_000_000,classes=12,degree=10,
                 exceptions=12,force=False,early=True):
        cols,indices=normalized(ua,tips)
        weights={x:len(v)for x,v in zip(cols,indices,strict=True)}
        def factory(*args):
            return Wide(*args,weights=weights,require=True,early=early)
        with patch.object(old,'Wide',factory):
            super().__init__(ua,tips,marks,budget,classes,degree,exceptions,force)
