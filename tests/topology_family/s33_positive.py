"""Disjoint intersections of convex DNA characters on rooted, named binary trees.

Use the mandatory splits of the selected skeletons as a common hierarchy.
Any remaining forbidden pair of ports is a cherry at a single junction.
Resolve constrained branches first, then insert the unrestricted branches.
No signed weights or topology deduplication are needed.
"""
from copy import copy
from functools import cache
from itertools import combinations
from math import prod

from optimal import check
from s32_cores import OneSite, canonical
from s32_intersect import Limit, compatible, extend
from u29_region import leaves


def insert(tree,edge,leaf):
    # Local split sides point away from the anchor. The edge opposite
    # the anchor has the whole set of other units as its side.
    return frozenset({x|leaf if edge!=x and edge&x==edge else x for x in tree}|{leaf,leaf|edge})


@cache
def bases(k):
    if k==3:
        return (frozenset((2,4,6)),)
    return tuple(insert(t,x,1<<(k-1)) for t in bases(k-1) for x in sorted(t))


@cache
def continuations(d):
    # From four leaves on, the at most six special units can form
    # at most three disjoint bad cherries. Subdividing either pendant
    # edge removes just that obstruction. Fill from the terminal row
    # to avoid a call stack proportional to the junction degree.
    rows = [()]*(d+1)
    rows[d] = (1,0,0,0)
    for j in range(d-1,3,-1):
        following = rows[j+1]
        rows[j] = tuple((2*j-3-2*b)*following[b]+(2*b*following[b-1] if b else 0)
                        for b in range(1+min(3,j//2)))
    return rows


@cache
def initial(d,k,bans):
    rows = []
    for t in bases(k):
        bad = tuple(pair for pair in bans if canonical(pair,(1<<k)-1,1) in t)
        width = continuations(d)[k][len(bad)]
        if width:
            rows.append((t,bad,width))
    return tuple(rows)


class Junction:
    def __init__(self,units,pairs):
        front = sorted({x for p in pairs for x in p})
        if len(front)>6:
            raise Limit("more than six constrained units at a junction")
        self.units = tuple(front+sorted(set(units)-set(front)))
        self.d = d = len(units)
        self.k = k = min(d,max(4,len(front)))
        self.full = sum(units)
        bans = tuple(sorted(sum(1<<self.units.index(x) for x in p) for p in pairs))
        self.choices = initial(d,k,bans)
        self.count = sum(w for _,_,w in self.choices)

    def options(self,t,j,bad):
        for edge in sorted(t):
            # The edge above all non-anchor leaves is the pendant
            # edge incident to the anchor itself.
            pendant = 1 if edge==(1<<j)-2 else edge if edge.bit_count()==1 else 0
            remaining = tuple(p for p in bad if not pendant&p)
            width = continuations(self.d)[j+1][len(remaining)]
            if width:
                yield edge,remaining,width

    def unrank(self,index):
        for t,bad,width in self.choices:
            if index<width:
                break
            index -= width
        else:
            raise ValueError("junction overflow")
        for j in range(self.k,self.d):
            for edge,rest,width in self.options(t,j,bad):
                if index<width:
                    t,bad = insert(t,edge,1<<j),rest
                    break
                index -= width
            else:
                raise ValueError("no valid edge")
        check(not bad and index==0,"undischarged cherry")
        for x in t:
            if 1<x.bit_count()<self.d-1:
                yield sum(self.units[b.bit_length()-1] for b in leaves(x))

    def rank(self,masks):
        # Restrict to one representative leaf per branch. No edge
        # internal to a branch can induce a nontrivial local split.
        reps = tuple(x&-x for x in self.units)
        t = {1<<j for j in range(1,self.d)}|{(1<<self.d)-2}
        for m in masks:
            side = canonical(m,self.full,reps[0])
            x = sum(1<<i for i,b in enumerate(reps) if b&side)
            if x:
                t.add(x)
        check(len(t)==2*self.d-3,"incomplete local tree")
        digits = []
        for j in reversed(range(self.k,self.d)):
            bit = 1<<j
            parent = min(x for x in t if x!=bit and x&bit)
            digits.append(parent^bit)
            t = {x&~bit for x in t if x!=bit}
        offset = 0
        for base,bad,width in self.choices:
            if base==t:
                break
            offset += width
        else:
            raise ValueError("excluded base")
        for j in range(self.k,self.d):
            target = digits.pop()
            for edge,rest,width in self.options(t,j,bad):
                if edge==target:
                    t,bad = insert(t,edge,1<<j),rest
                    break
                offset += width
            else:
                raise ValueError("excluded insertion")
        return offset


def compile_site(col):
    f = OneSite(col[0],"".join(col[1:]))
    for cuts,parts,_ in f.programs:
        pairs = frozenset(tuple(sorted((x,y))) for v in parts for x,y in combinations(v.ports,2))
        yield cuts,pairs


class Cell:
    def __init__(self,ua,required,pairs):
        self.required,self.pairs = required,pairs
        self.count = 0
        self.plan = []
        self.bans = set()
        full = 2*ua-1
        pending = set()
        for x,y in pairs:
            b = canonical(x|y,full,ua)
            if b in required:
                return
            if all(compatible(b,z) for z in required):
                pending.add((x,y))
                self.bans.add(b)
        roots = set(leaves(ua-1))
        for m in sorted(required):
            kids = {v for v in roots if v&m==v}
            check(sum(kids)==m and len(kids)>=2,"nonhierarchical splits")
            units = kids|{full^m}
            active = {(x,y) for x,y in pending if x in units and y in units}
            pending.difference_update(active)
            junction = Junction(units,active)
            if not junction.count:
                return
            self.plan.append(junction)
            roots.difference_update(kids)
            roots.add(m)
        check(not pending and roots=={ua-1},"lost port endpoints")
        self.count = prod(v.count for v in self.plan)


class Positive:
    """A rankable joint floor family. Empty means the floor is impossible.

    The default accepts all pairs of multistate partitions, compatible
    binary requirements and any extra factors that also fit the limits.
    """
    def __init__(self,ua,tips,limit=1_000_000):
        n = len(tips)
        if n<2 or not ua or any(len(w)!=len(ua) or set(w)-set("ACGT") for w in [ua,*tips]):
            raise ValueError("invalid alignment")
        self.ua = 1<<n
        self.score = 0
        self.cells = []
        self.products = self.peak = 0
        self.count = 0
        forced = {self.ua-1}
        factors = {}
        for col in zip(ua,*tips,strict=True):
            partition = tuple(sorted(sum(1<<i for i,x in enumerate(col[1:]+col[:1]) if x==s)
                                     for s in set(col)))
            self.score += len(partition)-1
            if sum(v.bit_count()>1 for v in partition)<2:
                continue
            if len(partition)==2:
                forced.add(next(x for x in partition if not x&self.ua))
            elif partition not in factors:
                factors[partition] = tuple(compile_site(col))
        self.multistate = len(factors)
        fixed = extend(frozenset(),forced)
        if fixed is None:
            return
        self.cells = [Cell(self.ua,fixed,frozenset())]
        self.peak = 1
        for key in sorted(factors,key=lambda k:(len(factors[k]),k)):
            options = factors[key]
            self.products += len(options)*len(self.cells)
            if self.products>limit:
                raise Limit("skeleton product budget")
            out = []
            for old in self.cells:
                for cuts,pairs in options:
                    e = extend(old.required,(x for x in cuts if x.bit_count()>1))
                    if e is not None:
                        cell = Cell(self.ua,e,old.pairs|pairs)
                        if cell.count:
                            out.append(cell)
            self.cells = out
            self.peak = max(self.peak,len(out))
            if not out:
                break
        self.count = sum(c.count for c in self.cells)

    def section(self,*marks):
        if any(not isinstance(m,int) or m<=0 or m>=self.ua for m in marks):
            raise ValueError("invalid clade")
        result = copy(self)
        result.cells = []
        for old in self.cells:
            e = extend(old.required,(m for m in marks if m.bit_count()>1))
            if e is not None:
                cell = old if e==old.required else Cell(self.ua,e,old.pairs)
                if cell.count:
                    result.cells.append(cell)
        result.count = sum(c.count for c in result.cells)
        return result

    def support(self,*marks):
        return self.section(*marks).count

    def rule(self,x,y):
        if x&y or not x or not y:
            raise ValueError("bad rule")
        return self.support(x,y,x|y)

    def unrank(self,index):
        if not isinstance(index,int) or not 0<=index<self.count:
            raise ValueError("out of range")
        for c in self.cells:
            if index<c.count:
                masks = set(c.required)
                for v in c.plan:
                    index,r = divmod(index,v.count)
                    masks.update(canonical(m,2*self.ua-1,self.ua) for m in v.unrank(r))
                check(len(masks)==self.ua.bit_length()-2,"lost clade")
                return tuple(sorted(masks))
            index -= c.count
        raise ValueError("empty family")

    def rank(self,masks):
        masks = tuple(masks)
        roots = set(leaves(self.ua-1))
        for m in sorted(masks):
            children = {x for x in roots if x&m==x}
            if len(children)!=2 or sum(children)!=m:
                raise ValueError("invalid resolution")
            roots.difference_update(children)
            roots.add(m)
        if roots!={self.ua-1}:
            raise ValueError("incomplete resolution")
        key = set(masks)
        start = 0
        for c in self.cells:
            if c.required<=key and not c.bans&key:
                j = 0
                for v in reversed(c.plan):
                    j = j*v.count+v.rank(masks)
                check(j<c.count and self.unrank(start+j)==tuple(sorted(masks)),"inverse rank")
                return start+j
            start += c.count
        raise ValueError("not a joint optimum")
