"""Exact search by sets of failed character partitions.

Keep a positive convex intersection on all retained partitions. Only
price deleted characters, and assign a physical name to its actual
failure set. The integer charge per omitted partition orders the search.
"""
from collections import Counter
from dataclasses import dataclass
from functools import cache
from itertools import product

from optimal import check
from s32_intersect import Limit, compatible
from s33_positive import Positive


@dataclass
class Entry:
    mask: int
    count: int
    edges: list

    def unrank(self,i):
        if not self.edges:
            check(not i,"bad singleton rank")
            return ()
        for a,b in self.edges:
            if i<a.count*b.count:
                x,y = divmod(i,b.count)
                return tuple(sorted((self.mask,*a.unrank(x),*b.unrank(y))))
            i -= a.count*b.count
        raise ValueError("outside profile")

    def rank(self,key):
        if not self.edges:
            return 0
        if self.mask in key:
            offset = 0
            for a,b in self.edges:
                if all(t.mask.bit_count()==1 or t.mask in key for t in (a,b)):
                    try:
                        return offset+a.rank(key)*b.count+b.rank(key)
                    except ValueError:
                        pass
                offset += a.count*b.count
        raise ValueError("outside profile")


class Filter:
    """Conditional DP on one positive cell. Resolve each named split once."""
    def __init__(self,n,cell,cols,meter,budget):
        self.full = (1<<n)-1
        self.cell,self.meter,self.budget = cell,meter,budget
        self.leaves = [tuple(1<<"ACGT".index(x) for x in states) for states in zip(*cols,strict=True)]
        self.zero = tuple(0 for _ in cols)

    def combine(self,x,y):
        self.meter["joins"] += 1
        if self.meter["joins"]>self.budget:
            raise Limit("excess profile budget")
        (a,p),(b,q) = x,y
        return (tuple(i&j or i|j for i,j in zip(a,b,strict=True)),
                tuple(u+v+int(not i&j) for i,j,u,v in zip(a,b,p,q,strict=True)))

    def solve(self):
        @cache
        def visit(m):
            if m.bit_count()==1:
                return {(self.leaves[m.bit_length()],self.zero):Entry(m,1,[])}
            if m in self.cell.bans or any(not compatible(m,e) for e in self.cell.required):
                return {}
            # A fully resolved hierarchy compatible with every required
            # clade contains them all. Keep the complete price vector for
            # ties so the root can test each individual failure.
            out = {}
            a = (m-1)&m
            while a:
                b = m^a
                if a<b and (left:=visit(a)):
                    for (x,u),(y,v) in product(left.items(),visit(b).items()):
                        key = self.combine(x,y)
                        if key not in out:
                            out[key] = Entry(m,0,[])
                        out[key].edges.append((u,v))
                        out[key].count += u.count*v.count
                a = (a-1)&m
            return out
        roots = visit(self.full)
        check(sum(v.count for v in roots.values())==self.cell.count,"lost complement resolution")
        for key,row in roots.items():
            yield self.combine(key,(self.leaves[0],self.zero))[1],row


def normalized(ua,tips):
    columns = {}
    for j,col in enumerate(zip(ua,*tips,strict=True)):
        names = {}
        pattern = "".join("ACGT"[names.setdefault(c,len(names))] for c in col)
        if sum(v>1 for v in Counter(pattern).values())>=2:
            columns.setdefault(pattern,[]).append(j)
    return tuple(columns),tuple(tuple(v) for v in columns.values())


def layers(weights):
    for amount,subset in sorted((sum(w for j,w in enumerate(weights) if i>>j&1),i)
                                for i in range(1<<len(weights))):
        yield amount,tuple(j for j in range(len(weights)) if subset>>j&1)


class Excess:
    """Disjoint, rankable optimum blocks, grouped by the exact overpayments."""
    def __init__(self,ua,tips,marks=(),budget=1_000_000,classes=12,filter_tips=10):
        marks = tuple(marks)
        self.blocks = []
        self.meter = Counter()
        self.allocations = Counter()
        self.count = 0
        self.n = n = len(tips)
        f = Positive(ua,tips,limit=budget).section(*marks)
        self.floor = f.score
        self.score = None
        self.columns,self.indices = normalized(ua,tips)
        self.weights = tuple(map(len,self.indices))
        self.ledger = []
        if not f.count and len(self.columns)>classes:
            raise Limit("excess subset limit")
        if f.count:
            self.ledger.append((0,(),f.count,"convex",f.count))
            self.offer((),(),f)
            return
        floor = [len(set(c))-1 for c in self.columns]
        ceilings = [len(c)-max(Counter(c).values())-b for c,b in zip(self.columns,floor,strict=True)]
        # The all-majority assignment to internal nodes bounds every
        # site. If excess is at most one, a first feasible deletion
        # certifies the price on its whole surviving family.
        feasible = []
        for amount,bad in layers(self.weights):
            if self.score is not None and amount>self.score-self.floor:
                break
            self.meter["subsets"] += 1
            if not bad:
                g = f
            else:
                kept = [c for j,c in enumerate(self.columns) if j not in bad]
                a,*rest = map("".join,zip(*(kept or ["A"*(n+1)]),strict=True))
                g = Positive(a,rest,limit=budget).section(*marks)
            self.meter["products"] += g.products
            if self.meter["products"]>budget:
                raise Limit("total skeleton products")
            if not g.count:
                self.ledger.append((amount,bad,0,"empty",0))
                continue
            if all(ceilings[j]==1 for j in bad) and not any(s.issubset(bad) for s in feasible):
                self.offer(bad,(1,)*len(bad),g)
                self.ledger.append((amount,bad,g.count,"unit",g.count))
            else:
                if n>filter_tips:
                    raise Limit("unresolved variable excess")
                assigned = 0
                for cell in g.cells:
                    program = Filter(n,cell,[self.columns[j] for j in bad],
                                     self.meter,budget)
                    for prices,entry in program.solve():
                        extra = tuple(p-floor[j] for p,j in zip(prices,bad,strict=True))
                        check(min(extra)>=0,"below site floor")
                        if all(extra):
                            self.offer(bad,extra,entry)
                            assigned += entry.count
                self.ledger.append((amount,bad,g.count,"filter",assigned))
            feasible.append(set(bad))

    def offer(self,bad,extra,block):
        allocation = [0]*len(self.columns)
        for j,c in zip(bad,extra,strict=True):
            allocation[j] = c
        value = self.floor+sum(w*c for w,c in zip(self.weights,allocation,strict=True))
        if self.score is None or value<self.score:
            self.blocks.clear()
            self.allocations.clear()
            self.count = 0
            self.score = value
        if value==self.score:
            self.allocations[tuple(allocation)] += block.count
            self.blocks.append(block)
            self.count += block.count

    def unrank(self,index):
        if not isinstance(index,int) or index<0 or index>=self.count:
            raise ValueError("outside family")
        for b in self.blocks:
            if index<b.count:
                return b.unrank(index)
            index -= b.count
        raise ValueError("outside family")

    def rank(self,masks):
        key = tuple(sorted(masks))
        offset = 0
        for b in self.blocks:
            try:
                j = b.rank(key)
            except ValueError:
                offset += b.count
                continue
            if b.unrank(j)==key:
                return offset+j
            raise ValueError("nonbinary input")
        raise ValueError("outside family")
