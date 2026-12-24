"""Condition a rankable common hierarchy by splitting only the touched junctions."""
from copy import copy
from functools import cache

from optimal import check
from s32_cores import double
from s32_intersect import Limit, compatible
from s33_positive import Junction, Positive as Base, initial


@cache
def mass(d,k,bans):
    return sum(v for _,_,v in initial(d,k,bans))


def local(units,pairs,build):
    active = [(a,b) for a,b in pairs if a in units and b in units]
    if build:
        junction = Junction(units,active)
        return junction.count,junction
    if not active:
        return double(len(units)-1),None
    front = sorted({x for p in active for x in p})
    if len(front)>6:
        raise Limit("more than six constrained units")
    d = len(units)
    bans = tuple(sorted(sum(1<<front.index(x) for x in p) for p in active))
    return mass(d,min(d,max(4,len(front))),bans),None


def refine(cell,ua,marks,build,meter=None):
    """Split the one smallest existing parent containing each new mask.

    A pair crossing the new edge becomes impossible. If the edge itself
    would realize a banned split the entire cell is rejected.
    """
    full = 2*ua-1
    pending = tuple(x for x in marks if x not in cell.required)
    if not pending:
        return cell.count,cell
    if not cell.bans.isdisjoint(pending):
        return 0,None
    count = cell.count
    patches = {}
    for mark in pending:
        host = min(m for m in cell.required if m&mark==mark)
        for m in patches:
            if m&mark==mark and m<host:
                host = m
        if host in patches:
            units,old,_ = patches[host]
        else:
            p = cell.index[host]
            units,old = p.units,p.count
        below = {v for v in units if mark&v==v}
        if sum(below)!=mark:
            return 0,None
        if meter is not None:
            meter["hosts"] += 1
            meter["units"] += len(units)
        count //= old
        for key,parts in ((mark,below|{full^mark}),(host,(set(units)-below)|{mark})):
            n,junction = local(parts,cell.pairs,build)
            if not n:
                return 0,None
            count *= n
            patches[key] = parts,n,junction
    if not build:
        return count,None
    out = copy(cell)
    out.count = count
    out.required = cell.required.union(pending)
    out.bans = {m for m in cell.bans if all(compatible(x,m) for x in pending)}
    out.index = cell.index.copy()
    out.index.update((m,z[2]) for m,z in patches.items())
    out.plan = [out.index[m] for m in sorted(out.index)]
    return count,out


class Positive(Base):
    def __init__(self,*args,**kw):
        super().__init__(*args,**kw)
        for cell in self.cells:
            cell.index = dict(zip(sorted(cell.required),cell.plan,strict=True))

    def marks(self,values):
        if any(not isinstance(m,int) or m<=0 or m>=self.ua for m in values):
            raise ValueError("invalid clade")
        return tuple(sorted({m for m in values if m.bit_count()>1}))

    def support(self,*values,meter=None):
        marks = self.marks(values)
        return sum(refine(c,self.ua,marks,False,meter)[0] for c in self.cells)

    def section(self,*values):
        marks = self.marks(values)
        result = copy(self)
        result.cells = []
        result.count = 0
        for c in self.cells:
            count,cell = refine(c,self.ua,marks,True)
            if count:
                result.cells.append(cell)
                result.count += count
        return result


class SignedRanks:
    """Reference rank order using only signed support, via successive splits.

    Scan the unordered splits of a required clade, then its two children.
    The live dictionary of constraints fixes the whole prefix in this order.
    Large degree is guarded separately from the signed product limit.
    """
    def __init__(self,signed,limit=12):
        self.base = signed
        self.n = signed.n
        self.limit = limit
        self.reads = 0

    def choose(self,i,key):
        if not 0<=i<self.base.count:
            raise ValueError("outside family")
        if self.n>self.limit:
            raise Limit("signed split scan")
        full = (1<<self.n)-1
        marks = {full}
        todo = [full]
        while todo:
            m = todo.pop()
            a = m&-m
            while a<(m^a):
                b = m^a
                children = tuple(x for x in (a,b) if x.bit_count()>1)
                self.reads += 1
                width = self.base.support(*marks,*children)
                if (key is None and i<width) or (key is not None and all(x in key for x in children)):
                    if not width:
                        raise ValueError("outside family")
                    marks.update(children)
                    todo.extend(children)
                    break
                i += width if key is not None else -width
                a = (a-m)&m
            else:
                raise ValueError("no split")
        if key is not None and (marks!=key or i>=self.base.count):
            raise ValueError("bad tree")
        return i,tuple(sorted(marks))

    def unrank(self,i):
        j,tree = self.choose(i,None)
        check(j==0,"signed residual rank")
        return tree

    def rank(self,tree):
        key = set(tree)
        if len(key)!=self.n-1 or len(tree)!=len(key):
            raise ValueError("bad name")
        return self.choose(0,key)[0]
