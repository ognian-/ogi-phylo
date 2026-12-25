"""Exchangeable *exceptional* children without dropping the physical names.

Two children are interchangeable for this caller only if every incoming
profile has the same multiplicity and their transposition fixes all cherry
bans (including bans with the exterior). Their internal names need not agree.
"""
from collections import defaultdict
from functools import cache
from itertools import product,combinations
from math import comb,prod
from unittest.mock import patch

from optimal import check
from s32_intersect import Limit
import s35_positive as old
from s35_positive import Assembly,Block,Union


def twins(units,children,pairs):
    neighbors = defaultdict(set)
    for x,y in pairs:
        neighbors[x].add(y)
        neighbors[y].add(x)
    signature = {x:tuple(sorted((p,z.count)for p,z in children[x].items()))for x in units}

    def same(a,b):
        return signature[a]==signature[b] and neighbors[a]-{b}==neighbors[b]-{a}

    groups = []
    for x in units:
        for g in groups:
            if same(x,g[0]):
                g.append(x)
                break
        else:
            groups.append([x])
    check(all(same(a,b) for g in groups for a,b in combinations(g,2)),'not a twin class')
    return tuple(map(tuple,groups))


def split_choices(pool,left):
    """Anchor the least member of the first nonempty class in the left daughter."""
    anchor = next(j for j,v in enumerate(pool) if v)
    width = 1
    for j,(items,k) in enumerate(zip(pool,left,strict=True)):
        required = int(j==anchor)
        width *= comb(len(items)-required,k-required)
    return width


def divide(pool,left,position):
    anchor = next(j for j,v in enumerate(pool) if v)
    a,b = [],[]
    for j,(items,k) in enumerate(zip(pool,left,strict=True)):
        r = int(j==anchor)
        position,i = divmod(position,comb(len(items)-r,k-r))
        seq = list(items[:r])
        k -= r
        for z in range(r,len(items)):
            n = comb(len(items)-z-1,k-1) if k else 0
            if i<n:
                seq.append(items[z])
                k -= 1
            else:
                i -= n
        check(not i and not k,'combination index')
        a.append(tuple(seq))
        b.append(tuple(x for x in items if x not in seq))
    check(not position,'outside split multiplicity')
    return tuple(a),tuple(b)


def locate(pool,target):
    anchor = next(j for j,v in enumerate(pool) if v)
    a,b = [],[]
    width,position = 1,0
    for j,items in enumerate(pool):
        r = int(j==anchor)
        take = tuple(x for x in items if x&target)
        a.append(take)
        b.append(tuple(x for x in items if not x&target))
        k = len(take)-r
        n = comb(len(items)-r,k)
        for z in range(r,len(items)):
            if not k:
                break
            if items[z]&target:
                k -= 1
            else:
                position += width*comb(len(items)-z-1,k-1)
        width *= n
    check(sum(map(sum,a))==target,'non-unit split')
    return tuple(a),tuple(b),position


class Row:
    def __init__(self,nums):
        self.nums = nums
        self.count = 0
        self.edges = []

    def put(self,left,right,p,width,size):
        self.edges.append((left,right,p,width,size))
        self.count += size

    def emit(self,scope,pool,i):
        for x,y,p,width,size in self.edges:
            if i>=size:
                i -= size
                continue
            if y is None:
                mask = sum(map(sum,pool))
                child = scope[mask][x]
                return mask,[(p,mask,child.unrank(i))]
            q,j = divmod(i,x.count*y.count)
            a,b = divide(pool,x.nums,q)
            l,r = divmod(j,y.count)
            u,A = x.emit(scope,a,l)
            v,B = y.emit(scope,b,r)
            # Forest lengths are assigned in the original numerical
            # postorder, independently of our temporary anchor.
            return u|v,(A+B if u<v else B+A)+[(p,None,())]
        raise ValueError('outside row')

    def index(self,scope,pool,shape,key):
        mask = sum(map(sum,pool))
        u,v,stem = shape[mask]
        i = 0
        if u:
            anchor = next(g[0] for g in pool if g)
            a,b,j = locate(pool,u if u&anchor else v)
            nums = tuple(map(len,a))
        for x,y,p,width,size in self.edges:
            if p==min(2,stem):
                try:
                    if y is None:
                        return i+scope[mask][x].rank(key)
                    if nums==x.nums:
                        l = x.index(scope,a,shape,key)
                        r = y.index(scope,b,shape,key)
                        return i+(j*x.count+l)*y.count+r
                except ValueError:
                    pass
            i += size
        raise ValueError('outside class')


class Top:
    def __init__(self,row,children,pool):
        self.row,self.children,self.pool = row,children,pool
        self.count = row.count

    def decode(self,i,steps):
        _,out = self.row.emit(self.children,self.pool,i)
        steps.extend(out)

    def rank(self,shape,key):
        return self.row.index(self.children,self.pool,shape,key)


class Wide(old.Wide):
    def vertex(self,m,junction,children):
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
        if len(pool)==k and not self.force:
            return super().vertex(m,junction,children)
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
    def __init__(self,*args,**kwargs):
        with patch.object(old,'Wide',Wide):
            super().__init__(*args,**kwargs)
