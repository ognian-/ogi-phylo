"""Variable-excess filtering on wide local hierarchies.

Reduce to individually tracked children plus an ordered forest of ordinary
children. A stem carrying two or more ordinary subtrees saturates its
incoming Fitch vector, so the profile DP need only remember the first two.
"""
from collections import Counter, defaultdict
from dataclasses import dataclass, field
from functools import cache
from itertools import product
from math import comb, prod

from optimal import check
from s32_cores import double
from s32_intersect import Limit
from s33_excess import Excess as Base, normalized, layers
from s34_excess import LocalFilter
from s34_positive import Positive


def low(x):
    return x & -x


class Forest:
    """Ordered list of q unordered nonempty rooted trees on h named units."""
    def __init__(self, names, meter):
        self.names = tuple(names)
        h = len(self.names)
        self.ways = [0, double(h)]
        for q in range(1, h):
            self.ways.append(self.ways[q]*2*(q+1)*(h-q)//(q*(2*h-q-1)))
        self.saved = {}
        self.meter = meter

    def intervals(self, u, v):
        # u mandatory ordinary blocks, with optional tails at v stems.
        for q in range(u, len(self.names)+1 if v else u+1):
            if q:
                yield q, self.ways[q], comb(q-u+v-1, v-1) if v else 1

    def count(self, u, v):
        if (u,v) not in self.saved:
            result = 0
            for q,m,c in self.intervals(u,v):
                result += m*c
                self.meter["coefficients"] += 1
            self.saved[u,v] = result
        return self.saved[u,v]

    def unrank(self, q, i):
        width = self.ways[q]
        steps = []
        for h in range(len(self.names), 0, -1):
            # Largest name either starts a new component, or subdivides
            # one of the 2(h-1)-q edges of an existing component.
            first = width*(q-1)//(2*h-q-1) if h>1 else width
            if i<first:
                width = first//q
                where,i = divmod(i,width)
                q -= 1
                steps.append((True,where))
            else:
                width = (width-first)//(2*h-2-q)
                where,i = divmod(i-first,width)
                steps.append((False,where))
        check(i==q==0,"residual forest")
        # Edge slots are vertices in creation order, including component
        # roots. Subdividing an edge does not renumber any existing slot.
        roots,parent,kids,values = [],[],[],[]
        for x,(singleton,j) in zip(self.names,reversed(steps),strict=True):
            i = len(parent)
            if singleton:
                roots.insert(j,i)
                parent.append(None)
            else:
                p = parent[j]
                if p is None:
                    roots[roots.index(j)] = i+1
                else:
                    kids[p][kids[p].index(j)] = i+1
                parent[j] = i+1
                parent.extend([i+1,p])
            kids.append([])
            values.append(x)
            if not singleton:
                kids.append([i,j])
                values.append(0)
        stack = list(roots)
        order = []
        while stack:
            i = stack.pop()
            order.append(i)
            stack.extend(kids[i])
        inner = []
        for i in reversed(order):
            if kids[i]:
                a,b = kids[i]
                values[i] = values[a]|values[b]
                inner.append(values[i])
        return [values[i] for i in roots],inner

    def rank(self, roots, inner):
        parent = {u:m for m,pair in inner.items() for u in pair}
        kids = {m:list(pair) for m,pair in inner.items()}
        q = len(roots)
        width = self.ways[q]
        ops = []
        for h in range(len(self.names),0,-1):
            x = self.names[h-1]
            first = width*(q-1)//(2*h-q-1) if h>1 else width
            v = parent.pop(x,None)
            if v is None:
                width = first//q
                ops.append((x,None,None,roots.index(x)*width,0))
                roots.remove(x)
                q -= 1
            else:
                width = (width-first)//(2*h-2-q)
                pair = kids.pop(v)
                pair.remove(x)
                y, = pair
                p = parent.pop(v,None)
                if p is None:
                    roots[roots.index(v)] = y
                    del parent[y]
                else:
                    kids[p][kids[p].index(v)] = y
                    parent[y] = p
                ops.append((x,v,y,first,width))
        check(not kids and not roots,"bad forest")
        slots = {}
        i = 0
        for x,v,y,start,step in reversed(ops):
            i += start
            slots[x] = len(slots)
            if v is not None:
                i += slots[y]*step
                slots[v] = len(slots)
        return i


def lengths(pads, extra, v, i):
    for p in pads:
        n = 0
        if p==2:
            v -= 1
            if not v:
                n = extra
            else:
                while i >= (s:=comb(extra-n+v-1,v-1)):
                    i -= s
                    n += 1
            extra -= n
        yield p+n
    check(i==extra==v==0,"bad composition")


def composition(actual, extra, v):
    i = 0
    for p in actual:
        if p>=2:
            v -= 1
            if v:
                i += sum(comb(extra-k+v-1,v-1) for k in range(p-2))
            extra -= p-2
    check(extra==v==0,"bad stem count")
    return i


@dataclass
class Skeleton:
    mask: int
    count: int = 0
    edges: list = field(default_factory=list)

    def decode(self, i, steps):
        for x,y,p in self.edges:
            width = x.count*(y.count if y else 1)
            if i<width:
                if y:
                    a,b = divmod(i,y.count)
                    x.decode(a,steps)
                    y.decode(b,steps)
                    steps.append((p,None,()))
                else:
                    steps.append((p,x.mask,x.unrank(i)))
                return
            i -= width
        raise ValueError("outside reduced row")

    def rank(self, shape, key):
        first,second,stems = shape[self.mask]
        i = 0
        for x,y,p in self.edges:
            if min(2,stems)==p and (not y or (x.mask,y.mask)==(first,second)):
                try:
                    if y:
                        return i+x.rank(shape,key)*y.count+y.rank(shape,key)
                    return i+x.rank(key)
                except ValueError:
                    pass
            i += x.count*(y.count if y else 1)
        raise ValueError("no reduced row")


class Assembly:
    """One local junction, shared by its outgoing profile rows."""
    def __init__(self, m, units, children, normal, meter):
        self.mask = m
        self.fixed = sum(normal)
        self.units = units
        self.ordinary = [next(iter(children[x].values())) for x in normal]
        self.multiplier = prod(z.count for z in self.ordinary)
        self.forest = Forest(normal,meter)

    def extract(self, key):
        # Reconstruct the binary tree *between* the immediate units. Unit
        # names are disjoint bit masks, and may themselves be internal nodes.
        owner = {}
        live = {}
        for u in self.units:
            live[low(u)] = u
            x = u
            while x:
                owner[low(x)] = u
                x ^= low(x)
        joins = {}
        for x in sorted(key):
            if not x or x & ~self.mask or not x & ~owner[low(x)]:
                continue
            a = live.get(low(x))
            if a is None or x&a!=a or x==a:
                raise ValueError("bad local clade")
            b = live.pop(low(x^a),None)
            if b!=x^a:
                raise ValueError("lost children")
            joins[x] = a,b
            live[low(x)] = x
        if tuple(live.values())!=(self.mask,):
            raise ValueError("incomplete assembly")
        shape,roots = {},[]
        def peel(x):
            stem = []
            while x in joins:
                a,b = joins[x]
                if a & ~self.fixed and b & ~self.fixed:
                    break
                if b & ~self.fixed:
                    a,b = b,a
                stem.append(b)
                x = a
            u,v = 0,0
            if x in joins:
                a,b = sorted(joins[x],key=lambda t:t & ~self.fixed)
                u,v = peel(a),peel(b)
            roots.extend(reversed(stem))
            reduced = x & ~self.fixed
            shape[reduced] = u,v,len(stem)
            return reduced
        peel(self.mask)
        return shape,roots,{m:v for m,v in joins.items() if not m & ~self.fixed}


class Block:
    """A rankable product of skeleton, ordinary forest and unit interiors."""
    def __init__(self, assembly, root, u, v):
        self.a,self.root,self.u,self.v = assembly,root,u,v
        self.mask = assembly.mask
        self.factor = assembly.forest.count(u,v)
        self.count = self.factor*root.count*assembly.multiplier

    def unrank(self,i):
        masks = set()
        for z in self.a.ordinary:
            i,j = divmod(i,z.count)
            masks.update(z.unrank(j))
        j,i = divmod(i,self.factor)
        steps = []
        self.root.decode(j,steps)
        for q,width,c in self.a.forest.intervals(self.u,self.v):
            if i<width*c:
                break
            i -= width*c
        else:
            raise ValueError("outside assembly")
        j,k = divmod(i,width)
        roots,internal = self.a.forest.unrank(q,k)
        masks.update(internal)
        sizes = lengths((s[0] for s in steps),q-self.u,self.v,j)
        stack = []
        forest = iter(roots)
        for (_,x,child),r in zip(steps,sizes,strict=True):
            if x is None:
                x = stack.pop()|stack.pop()
                masks.add(x)
            else:
                masks.update(child)
            for _ in range(r):
                x |= next(forest)
                masks.add(x)
            stack.append(x)
        check(stack==[self.mask] and next(forest,None) is None,"bad assembly")
        return tuple(sorted(masks))

    def rank(self,key,shape,roots,inner):
        j = self.root.rank(shape,key)
        i = j*self.factor
        for q,width,c in self.a.forest.intervals(self.u,self.v):
            if q==len(roots):
                break
            i += width*c
        else:
            raise ValueError("outside stem count")
        i += width*composition((z[-1] for z in shape.values()),q-self.u,self.v)
        i += self.a.forest.rank(roots,inner)
        for z in reversed(self.a.ordinary):
            i = i*z.count+z.rank(key)
        return i


@dataclass
class Union:
    mask: int
    count: int = 0
    blocks: list = field(default_factory=list)

    def unrank(self, i):
        for b in self.blocks:
            if i<b.count:
                return b.unrank(i)
            i -= b.count
        raise ValueError("outside local family")

    def rank(self, key):
        if self.mask not in key:
            raise ValueError("outside assembly")
        shape,roots,inner = self.blocks[0].a.extract(key)
        u = sum(min(2,z[-1]) for z in shape.values())
        v = sum(z[-1]>=2 for z in shape.values())
        i = 0
        for b in self.blocks:
            if b.u==u and b.v==v:
                try:
                    return i+b.rank(key,shape,roots.copy(),inner)
                except ValueError:
                    pass
            i += b.count
        raise ValueError("outside local family")


class Wide(LocalFilter):
    def __init__(self,n,cell,cols,meter,budget,degree=10,exceptions=6,force=False):
        super().__init__(n,cell,cols,meter,budget,degree)
        self.exceptions,self.force = exceptions,force

    def vertex(self,m,junction,children):
        units = tuple(sorted(children))
        pairs = [(x,y) for x,y in self.cell.pairs if x in junction.units and y in junction.units]
        active = {x for p in pairs for x in p}
        groups = defaultdict(list)
        for x in units:
            if x not in active and len(children[x])==1:
                states,_ = next(iter(children[x]))
                groups[states].append(x)
        group = max(groups.values(),key=len,default=[])
        # At least two exceptional units simplify checking exterior cherries.
        normal = group[:len(units)-2]
        k = len(units)-len(normal)
        if not normal or k>self.exceptions or (len(units)<=self.degree and not self.force):
            return super().vertex(m,junction,children)
        if not self.force:
            flat = self.uniform(m,[children[x] for x in units],junction)
            if flat is not None:
                self.meter["vertices"] += 1
                return flat
        self.meter["vertices"] += 1
        self.meter["wide"] += 1
        self.meter["peak_degree"] = max(self.meter["peak_degree"],len(units))
        self.meter["exceptional"] = max(self.meter["exceptional"],k)
        self.meter["banned"] += len(pairs)
        self.meter["multiple"] += sum(len(v)>1 for v in children.values())
        assembly = Assembly(m,units,children,normal,self.meter)
        self.meter["ordinary"] += len(normal)
        common,_ = next(iter(children[normal[0]]))
        costs = [next(iter(children[x]))[1] for x in normal]
        debit = tuple(map(sum,zip(*costs,strict=True)))
        self.meter["ambiguous"] += int(any(x.bit_count()>1 for x in common))
        special = tuple(x for x in units if x & ~assembly.fixed)
        above = (2*self.full+1)^m
        no_root = {x|y for x,y in pairs if above in (x,y)}
        no_pair = {x|y for x,y in pairs if above not in (x,y)}
        top = (1<<k)-1

        @cache
        def visit(bits):
            self.meter["reduced_masks"] += 1
            mask = sum(x for i,x in enumerate(special) if bits>>i&1)
            rows = {}
            def attach(profile,left,right,u,v,forbid_root):
                for p in range(min(2,len(normal)-u)+1):
                    if p:
                        profile = self.combine(profile,(common,self.zero))
                    if bits==top and (not u+p or (not p and forbid_root)):
                        continue
                    key = profile,u+p,v+(p==2)
                    row = rows.get(key)
                    if row is None:
                        rows[key] = row = Skeleton(mask)
                    row.count += left.count*(right.count if right else 1)
                    row.edges.append((left,right,p))
                    self.meter["productions"] += 1
                    if self.meter["productions"]>self.budget:
                        raise Limit("reduced production budget")
            if bits.bit_count()==1:
                for profile,x in children[mask].items():
                    attach(profile,x,None,0,0,False)
            else:
                x = (bits-1)&bits
                while x:
                    y = bits^x
                    if x<y:
                        for ((a,s,t),l),((b,z,w),r) in product(visit(x).items(),visit(y).items()):
                            if s+z>len(normal) or (not s+z and mask in no_pair):
                                continue
                            ban = (not s and (l.mask|above) in no_root or
                                   not z and (r.mask|above) in no_root)
                            attach(self.combine(a,b),l,r,s+z,t+w,ban)
                    x = (x-1)&bits
            return rows

        final = visit(top)
        visit.cache_clear()
        out = {}
        for ((states,cost),u,v),tree in final.items():
            block = Block(assembly,tree,u,v)
            if block.count:
                key = states,tuple(a+b for a,b in zip(cost,debit,strict=True))
                row = out.setdefault(key,Union(m))
                row.blocks.append(block)
                row.count += block.count
        self.meter["outgoing"] += len(out)
        return out
class Excess(Base):
    """S34 exact failure search with the wide-junction filter."""
    def __init__(self,ua,tips,marks=(),budget=1_000_000,classes=12,degree=10,exceptions=6,force=False):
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
                    program = Wide(n,cell,[self.columns[j] for j in bad],
                                     self.meter,budget,degree,exceptions,force)
                    for prices,entry in program.solve():
                        extra = tuple(p-floor[j] for p,j in zip(prices,bad,strict=True))
                        check(min(extra)>=0,"below site floor")
                        if all(extra):
                            self.offer(bad,extra,entry)
                            assigned += entry.count
                self.ledger.append((amount,bad,g.count,"filter",assigned))
            feasible.append(set(bad))
