"""Reversed clade-price polynomials on signed hierarchies, with one to three axes."""
from bisect import bisect_right
from collections import defaultdict
from functools import lru_cache

from a19_repack import check
from a24_volume import Factors
from a28_tail import Overflow
from joint import resolutions


class Meter:
    """Bound admitted coefficients, pair scans and actual integer products."""
    def __init__(self,products=3000000,scans=16000000,slots=1000000):
        self.max_products,self.max_scans,self.max_slots = products,scans,slots
        self.products = self.scans = self.slots = self.peak = 0

    def allocate(self,n):
        if self.slots+n>self.max_slots:
            raise Overflow('slots')
        self.slots += n
        self.peak = max(self.peak,n)


def plus(a,b):
    return tuple(x+y for x,y in zip(a,b,strict=True))


def minus(a,b):
    return tuple(x-y for x,y in zip(a,b,strict=True))


def compile_node(n,marks,dimension,bill):
    """Choose one maximal local mark at a time, keeping exact coordinate maxima."""
    xs = sorted(marks,key=lambda x:(x.bit_count(),x))
    check(all(1<x.bit_count()<n for x in xs),'improper local mark')
    overlap = [sum(1<<j for j,y in enumerate(xs) if x&y) for x in xs]
    inside = [sum(1<<j for j,y in enumerate(xs) if x!=y and x&y==y) for x in xs]
    nodes = {0:((0,)*dimension,None)}
    def solve(bits):
        if bits in nodes:
            return nodes[bits][0]
        todo,seen = bits&-bits,0
        while todo:
            bit = todo&-todo
            seen |= bit
            todo = (todo|overlap[bit.bit_length()-1]&bits)&~seen
        if bits!=seen:
            instruction = seen,bits^seen
            top = plus(solve(seen),solve(bits^seen))
        else:
            i = bits.bit_length()-1
            x = xs[i]
            w,ban = marks[x]
            skip,kids,away = bits^(1<<i),bits&inside[i],bits&~overlap[i]
            a = solve(skip)
            b = plus(solve(kids),solve(away))
            if not ban:
                b = plus(b,w)
            top = tuple(map(max,a,b))
            check(not ban or a==top,'forbidden mark increased maximum')
            instruction = skip,kids,away,x.bit_count(),minus(top,a),minus(top,b),w,ban
        bill.allocate(1)
        nodes[bits] = top,instruction
        return top
    full = (1<<len(xs))-1
    return n,full,nodes,solve(full)


class Algebra:
    """One guard bit in each digit tests every coordinate without a carry."""
    def __init__(self,limit,bill):
        self.limit,self.bill = limit,bill
        self.guard = self.offset = 0
        self.strides = []
        stride = 1
        for d in limit:
            self.strides.append(stride)
            sentinel = 1<<d.bit_length()
            self.guard += stride*sentinel
            self.offset += stride*(sentinel-1-d)
            stride *= 2*sentinel
        self.first = (1<<(limit[0].bit_length()+1))-1
        self.degree = stride

    def pack(self,shift):
        check(min(shift)>=0,'negative deficit shift')
        if any(x>d for x,d in zip(shift,self.limit,strict=True)):
            return None
        return sum(x*k for x,k in zip(shift,self.strides,strict=True))

    def trim(self,poly):
        self.bill.allocate(len(poly))
        return {k:v for k,v in poly.items() if v}

    def shift(self,out,p,charge,fee,sign):
        base = charge*self.degree+fee
        offset,guard = self.offset,self.guard
        for k,v in p.items():
            dest = k+base
            if (dest+offset)&guard==0:
                out[dest] += sign*v

    def multiply(self,p,q):
        if not p or not q:
            return {}
        if len(p)<len(q):
            p,q = q,p
        first,dx = self.first,self.limit[0]
        order = sorted(q.items(),key=lambda z:z[0]&first)
        ys = [k&first for k,v in order]
        out = defaultdict(int)
        guard,offset,bill = self.guard,self.offset,self.bill
        for i,v in p.items():
            length = bisect_right(ys,dx-(i&first))
            if bill.scans+length>bill.max_scans:
                raise Overflow('scans')
            bill.scans += length
            for j,w in order[:length]:
                k = i+j
                if (k+offset)&guard:
                    continue
                if bill.products==bill.max_products:
                    raise Overflow('products')
                bill.products += 1
                out[k] += v*w
            if bill.slots+len(out)>bill.max_slots:
                raise Overflow('slots')
        return self.trim(out)

    def evaluate(self,compiled,outside=None):
        n,full,nodes,_ = compiled
        def emit(size,bits):
            out = defaultdict(int)
            for k,v in poly(bits).items():
                d,t = divmod(k,self.degree)
                check(d<size,'overcontracted')
                out[t] += resolutions(size-d)*v
            check(all(v>=0 for v in out.values()) and sum(out.values())<=resolutions(size),
                  'invalid signed histogram')
            return self.trim(out)

        @lru_cache(maxsize=None)
        def poly(bits):
            if bits==0:
                return {0:1}
            state = nodes[bits][1]
            if len(state)==2:
                return self.multiply(poly(state[0]),poly(state[1]))
            skip,kids,away,k,s,t,w,ban = state
            out = defaultdict(int)
            shift = self.pack(s)
            if shift is not None:
                self.shift(out,poly(skip),0,shift,1)
            shift = self.pack(t)
            if shift is not None:
                both = self.multiply(emit(k,kids),poly(away))
                if not ban:
                    self.shift(out,both,k-1,shift,1)
                    shift = self.pack(plus(t,w))
                if shift is not None:
                    self.shift(out,both,k-1,shift,-1)
            return self.trim(out)
        try:
            if outside is not None:
                from a29_join import terminal
                return terminal(self,n,full,nodes,outside,poly,emit,minus)
            return emit(n,full)
        finally:
            poly.cache_clear()


def count(n,need,ban,prices,bill,*,prefix=True):
    """Each price has the form (threshold, fee). Bans are enforced exactly."""
    check(1<=len(prices)<=3 and not need&ban,'invalid signed term')
    f = Factors(n,need,frozenset())
    target = tuple(a-sum(w.get(x,0) for x in need) for a,w in prices)
    universe = ban.union(*(w.keys() for a,w in prices))
    groups = defaultdict(dict)
    for x in sorted(universe-need):
        v,y = f.locate(x)
        if not y:
            continue
        check(y not in groups[v],'aliased mark')
        groups[v][y] = tuple(w.get(x,0) for a,w in prices),x in ban
    nodes = [compile_node(len(f.parts[v]),g,len(prices),bill) for v,g in groups.items()]
    top = (0,)*len(prices)
    for _,_,_,t in nodes:
        top = plus(top,t)
    if any(t<h for t,h in zip(top,target,strict=True)):
        return 0
    ops = Algebra(minus(top,tuple(max(0,x) for x in target)),bill)
    factor,poly = f.total,{0:1}
    if prefix and nodes:
        nodes.sort(key=lambda t:t[1])
        outside = []
        for node in nodes:
            factor,r = divmod(factor,resolutions(node[0]))
            check(r==0,'bad required factor')
            if node is not nodes[-1]:
                outside.append(ops.evaluate(node))
        total = factor*ops.evaluate(nodes[-1],outside)
        check(0<=total<=f.total,'bad signed terminal')
        return total
    for node in nodes:
        factor,r = divmod(factor,resolutions(node[0]))
        check(r==0,'bad required factor')
        poly = ops.multiply(poly,ops.evaluate(node))
        if not poly:
            return 0
    total = sum(poly.values())*factor
    check(0<=total<=f.total,'bad signed count')
    return total
