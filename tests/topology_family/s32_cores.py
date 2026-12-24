"""An all-optima index for one unambiguous DNA column, including the ancestor.

A skeleton is the unrooted tree after contracting each minimal color
subtree. At a color, insert one port for each neighboring component on
any edge of that color's core. The pendant edges of earlier ports are
excluded. Local units are actual terminal masks, disjoint at this vertex.
"""
from copy import copy
from functools import cache
from itertools import product
from math import prod

from optimal import check
from u29_region import leaves


def canonical(side, full, anchor):
    return full^side if side&anchor else side


@cache
def skeletons(colors):
    """Pruefer trees, labeling only the colors and forgetting Steiner IDs."""
    if colors==1:
        return (((),((),)),)
    result = set()
    for extra in range(colors-1):
        n = colors+extra
        for seq in product(range(n),repeat=n-2):
            if any(seq.count(j)!=2 for j in range(colors,n)):
                continue
            live = set(range(n))
            graph = [set() for _ in live]
            def link(a,b):
                graph[a].add(b)
                graph[b].add(a)
            for i,j in enumerate(seq):
                x = min(live-set(seq[i:]))
                link(x,j)
                live.remove(x)
            link(*live)
            def component(j,away):
                return (1<<j if j<colors else 0)+sum(component(x,j) for x in graph[j]-{away})
            parts = tuple(tuple(sorted(component(x,j) for x in adj)) for j,adj in enumerate(graph))
            cuts = tuple(sorted({canonical(s,(1<<colors)-1,1) for row in parts for s in row}))
            check(len(cuts)==n-1,"collapsed skeleton")
            result.add((cuts,parts[:colors]))
    return tuple(sorted(result))


@cache
def double(n):
    return prod(range(1,2*n-2,2))


def refinements(units,marks):
    """Resolve a laminar hierarchy. Each mark is a local clade mask."""
    full = (1<<units)-1
    groups = {full} | {m for m in marks if m.bit_count()>1}
    roots = set(leaves(full))
    count = 1
    for m in sorted(groups):
        kids = {x for x in roots if x&m==x}
        if sum(kids)!=m:
            return 0
        count *= double(len(kids))
        roots.difference_update(kids)
        roots.add(m)
    return count


class Junction:
    """All refinements except cherries of two naked ports."""
    def __init__(self,own,ports):
        self.units = own+ports
        self.ports = frozenset(ports)
        self.radices = [2*j-1-max(0,j-len(own)) for j in range(1,len(self.units))]
        self.parent = sum(self.units)
        self.count = prod(self.radices)

    def unrank(self,index):
        steps = []
        for r in reversed(self.radices):
            index,i = divmod(index,r)
            steps.append(i)
        check(index==0,"overflow")
        tree = {self.units[0]}
        for u,r in zip(self.units[1:],self.radices,strict=True):
            candidates = sorted(tree-self.ports)
            check(len(candidates)==r,"wrong radix")
            x = candidates[steps.pop()]
            tree = {m|u if x&m==x and x!=m else m for m in tree}
            tree.update((x|u,u))
        return tree-set(self.units)

    def rank(self,physical):
        tree = {m for m in physical if m&self.parent==m and
                not any(m&unit==m for unit in self.units)}
        tree.update(self.units)
        tree.add(self.parent)
        digits = []
        for u in reversed(self.units[1:]):
            parent = min(m for m in tree if m!=u and u&m==u)
            tree = {m&~u for m in tree if m!=u}
            digits.append(sorted(tree-self.ports).index(parent^u))
        z = 0
        for r in self.radices:
            z = z*r+digits.pop()
        return z


class Local:
    def __init__(self,color,ports,all_bits):
        self.full = all_bits
        self.anchor = color&-color
        own = tuple(leaves(color^self.anchor))
        self.own = len(own)
        self.units = own+ports
        self.ports = frozenset(ports)
        self.plan = [Junction(own,ports)]
        self.count = self.plan[0].count
        self.marks = frozenset()
        self.forbidden = [m<<self.own for m in range(1<<len(ports)) if m.bit_count()>=2]
        check(sum(self.units)==all_bits^self.anchor,"bad partition")
        check(self.own or len(ports)==1,"singleton with several branches")
        check(self.support([])==self.count,"port count")

    def support(self,required):
        if not self.own:
            return int(not required)
        terms = set()
        for edge in self.marks.union(required):
            side = canonical(edge,self.full,self.anchor)
            if any(0 < side&u < u for u in self.units):
                return 0
            terms.add(sum(1<<j for j,u in enumerate(self.units) if u&side))
        # A vertex off the minimal subtree separates at least two
        # ports from all color tips. Such a port-only clade is forbidden.
        count = 0
        for subset in range(1<<len(self.forbidden)):
            fixed = terms | {m for j,m in enumerate(self.forbidden) if subset>>j&1}
            count += (-1)**subset.bit_count()*refinements(len(self.units),fixed)
        return count

    def section(self,required):
        """Refine the hierarchy of demanded local cuts at each junction."""
        total = self.support(required)
        if not total:
            return None
        new = copy(self)
        new.marks = self.marks.union(required)
        marks = {canonical(m,self.full,self.anchor) for m in new.marks}
        roots = set(self.units)
        new.plan = []
        for m in sorted((marks|{self.full^self.anchor})-roots):
            kids = {x for x in roots if x&m==x}
            own = tuple(sorted(kids-self.ports))
            check(len(kids)>=2 and sum(kids)==m and own,"invalid local junction")
            new.plan.append(Junction(own,tuple(sorted(kids&self.ports))))
            roots.difference_update(kids)
            roots.add(m)
        new.count = prod(j.count for j in new.plan)
        check(new.count==total,"inclusion-exclusion discrepancy")
        return new

    def unrank(self,index):
        tree = set()
        for j in self.plan:
            index,i = divmod(index,j.count)
            tree.update(j.unrank(i))
        return tree-{self.full^self.anchor}

    def rank(self,physical):
        local = {canonical(m,self.full,self.anchor) for m in physical}
        index = 0
        for j in reversed(self.plan):
            index = index*j.count+j.rank(local)
        return index


class OneSite:
    """Pass the UA separately, then the named tip symbols in bit order."""
    def __init__(self,ua,tips):
        if len(ua)!=1 or len(tips)<2 or set(ua+tips)-set("ACGT"):
            raise ValueError("unambiguous DNA and at least two tips required")
        self.ua = 1<<len(tips)
        self.full = 2*self.ua-1
        self.colors = tuple(sum(1<<i for i,t in enumerate(tips+ua) if x==t)
                            for x in sorted(set(ua+tips)))
        self.score = len(self.colors)-1
        self.programs = []
        def lift(bits):
            return sum(c for j,c in enumerate(self.colors) if bits>>j&1)
        self.count = 0
        for edges,parts in skeletons(len(self.colors)):
            if any(c.bit_count()==1 and len(p)!=1 for c,p in zip(self.colors,parts)):
                continue
            cuts = frozenset(canonical(lift(m),self.full,self.ua) for m in edges)
            local = tuple(Local(c,tuple(lift(x) for x in p),self.full)
                          for c,p in zip(self.colors,parts,strict=True))
            count = prod(v.count for v in local)
            self.programs.append((cuts,local,count))
            self.count += count

    def project(self,masks):
        needed,by = set(),[set() for _ in self.colors]
        if any(not isinstance(x,int) or x<=0 or x>=self.ua for x in masks):
            raise ValueError("invalid clade mask")
        for x in masks:
            cut = [j for j,c in enumerate(self.colors) if 0 < c&x < c]
            if len(cut)>1:
                return None
            if cut:
                by[cut[0]].add(x)
            else:
                needed.add(x)
        return needed,by

    def support(self,*masks):
        z = self.project(masks)
        if z is None:
            return 0
        required,by = z
        return sum(prod(v.support(q) if q else v.count for v,q in zip(local,by))
                   for edges,local,_ in self.programs if required<=edges)

    def section(self,*masks):
        """An index over just the members displaying all requested masks."""
        sub = copy(self)
        sub.programs = []
        sub.count = 0
        z = self.project(masks)
        if z is None:
            return sub
        required,by = z
        for edges,local,_ in self.programs:
            if not required<=edges:
                continue
            parts = tuple(v.section(q) if q else v for v,q in zip(local,by))
            if None in parts:
                continue
            count = prod(v.count for v in parts)
            sub.programs.append((edges,parts,count))
            sub.count += count
        return sub

    def rule(self,x,y):
        if x&y or not x or not y:
            raise ValueError("not a binary rule")
        return self.support(x,y,x|y)

    def unrank(self,index):
        if not 0<=index<self.count:
            raise ValueError("out of range")
        for edges,local,count in self.programs:
            if index>=count:
                index -= count
                continue
            clades = {self.ua-1} | {m for m in edges if m.bit_count()>1}
            for v in local:
                index,i = divmod(index,v.count)
                for m in v.unrank(i):
                    clades.add(canonical(m,self.full,self.ua))
            check(len(clades)==self.ua.bit_length()-2,"lost proper clade")
            return tuple(sorted(clades))
        raise ValueError("out of range")

    def rank(self,masks):
        key = tuple(sorted(masks))
        z = self.project(key)
        if z is None:
            raise ValueError("not convex")
        roots = set(leaves(self.ua-1))
        for m in key:
            children = {x for x in roots if x&m==x}
            if len(children)!=2 or sum(children)!=m:
                raise ValueError("invalid resolution")
            roots.difference_update(children)
            roots.add(m)
        if len(roots)!=1 or not self.support(*key):
            raise ValueError("not a member")
        required,by = z
        start = 0
        for edges,local,count in self.programs:
            if {m for m in edges if m.bit_count()>1 and m<self.ua-1}==required-{self.ua-1}:
                index = 0
                for v,q in reversed(list(zip(local,by))):
                    index = index*v.count+v.rank(q)
                if index<count and key==self.unrank(start+index):
                    return start+index
            start += count
        raise ValueError("not in family")


def joint_index(ua,tips):
    """Index all joint optima at the sitewise floor, or return None for
    several distinct multistate constraints. Zero leaves the optimum open.
    """
    if len(tips)<2 or not ua or any(len(x)!=len(ua) or set(x)-set("ACGT") for x in [ua,*tips]):
        raise ValueError("invalid alignment")
    chosen = None
    marks = set()
    price = 0
    for col in zip(ua,*tips,strict=True):
        groups = tuple(sorted(sum(1<<j for j,x in enumerate(col) if x==s) for s in set(col)))
        price += len(groups)-1
        # A singleton has no internal core. At most one repeated state
        # imposes no condition on the physical tree.
        repeated = tuple(x for x in groups if x.bit_count()>1)
        if len(repeated)<=1:
            continue
        if len(groups)==2:
            marks.add(next(m for m in groups if not m&1)>>1)
        elif chosen is None:
            chosen = (repeated,col)
        elif chosen[0]!=repeated:
            return None
    a,*t = chosen[1] if chosen else "A"*(len(tips)+1)
    f = OneSite(a,"".join(t))
    sub = f.section(*marks)
    sub.score = price
    return sub
