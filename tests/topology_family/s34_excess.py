"""Variable excess on the live children of each required clade."""
from collections import Counter
from dataclasses import dataclass
from functools import cache, reduce
from itertools import product
from math import prod
from operator import and_

from optimal import check
from s32_cores import canonical
from s32_intersect import Limit
from s33_excess import Filter, Entry, normalized, layers, Excess as Search
from s34_positive import Positive


@dataclass
class Uniform:
    """All legal local trees give the same dropped-column message."""
    mask: int
    count: int
    junction: object
    children: tuple
    ua: int

    def unrank(self,i):
        masks = {self.mask}
        for v in self.children:
            i,j = divmod(i,v.count)
            masks.update(v.unrank(j))
        masks.update(canonical(m,2*self.ua-1,self.ua) for m in self.junction.unrank(i))
        return tuple(sorted(masks))

    def rank(self,key):
        if self.mask not in key:
            raise ValueError("outside uniform branch")
        i = self.junction.rank(key)
        for v in reversed(self.children):
            i = i*v.count+v.rank(key)
        return i


class LocalFilter(Filter):
    def __init__(self,n,cell,cols,meter,budget,degree):
        super().__init__(n,cell,cols,meter,budget)
        self.degree = degree

    def uniform(self,m,units,junction):
        if any(len(x)!=1 for x in units):
            return
        keys = [next(iter(v)) for v in units]
        states,prices = zip(*keys,strict=True)
        self.meter["intersections"] += len(units)-1
        profile = tuple(reduce(and_,c) for c in zip(*states,strict=True))
        if not all(profile):
            return
        # A nonempty common intersection per column survives every
        # binary reduction with no extra change, including ambiguous sets.
        self.meter["uniform"] += 1
        cost = tuple(map(sum,zip(*prices,strict=True)))
        children = tuple(next(iter(v.values())) for v in units)
        count = junction.count*prod(x.count for x in children)
        return {(profile,cost):Uniform(m,count,junction,children,self.full+1)}

    def vertex(self,m,junction,children):
        self.meter["vertices"] += 1
        units = tuple(sorted(children))
        flat = self.uniform(m,[children[k] for k in units],junction)
        if flat is not None:
            return flat
        k = len(units)
        if k>self.degree:
            raise Limit("variable live degree")
        self.meter["peak"] = max(self.meter["peak"],k)
        self.meter["variable"] += 1
        # A dense bit now stands for a whole required child. Its incoming
        # states already count every resolution of that physical subtree.
        @cache
        def visit(bits):
            self.meter["masks"] += 1
            if bits.bit_count()==1:
                return children[units[bits.bit_length()-1]]
            mask = sum(x for i,x in enumerate(units) if bits>>i&1)
            if mask in self.cell.bans:
                return {}
            out = {}
            x = (bits-1)&bits
            while x:
                y = bits^x
                if x<y and (left:=visit(x)):
                    for (a,l),(b,r) in product(left.items(),visit(y).items()):
                        key = self.combine(a,b)
                        if key not in out:
                            out[key] = Entry(mask,0,[])
                        out[key].edges.append((l,r))
                        out[key].count += l.count*r.count
                x = (x-1)&bits
            return out
        result = visit((1<<k)-1)
        visit.cache_clear()
        return result

    def solve(self):
        live = {1<<j:{(self.leaves[j+1],self.zero):Entry(1<<j,1,[])}
                for j in range(self.full.bit_length())}
        for m,junction in zip(sorted(self.cell.required),self.cell.plan,strict=True):
            kids = {v:live.pop(v) for v in junction.units if not v&(self.full+1)}
            check(sum(kids)==m,"bad required clade")
            live[m] = self.vertex(m,junction,kids)
            expected = junction.count*prod(sum(x.count for x in group.values()) for group in kids.values())
            check(sum(x.count for x in live[m].values())==expected,"lost local mass")
        roots = live[self.full]
        check(len(live)==1 and sum(v.count for v in roots.values())==self.cell.count,"lost global mass")
        for key,row in roots.items():
            yield self.combine(key,(self.leaves[0],self.zero))[1],row


class Excess(Search):
    """Same exact failure allocations as S33 with local degree and work guards."""
    def __init__(self,ua,tips,marks=(),budget=1_000_000,classes=12,degree=10):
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
                assigned = 0
                for cell in g.cells:
                    program = LocalFilter(n,cell,[self.columns[j] for j in bad],
                                     self.meter,budget,degree)
                    for prices,entry in program.solve():
                        extra = tuple(p-floor[j] for p,j in zip(prices,bad,strict=True))
                        check(min(extra)>=0,"below site floor")
                        if all(extra):
                            self.offer(bad,extra,entry)
                            assigned += entry.count
                self.ledger.append((amount,bad,g.count,"filter",assigned))
            feasible.append(set(bad))
