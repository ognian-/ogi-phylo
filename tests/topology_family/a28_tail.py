"""Simultaneous clade-price tails counted inward from compatible maxima.

Each clade x can contribute X_x, Y_x, or both. Coordinate maxima may come
from different trees. Deficits from those maxima have nonnegative degrees
even in the signed expansion, allowing exact truncation in both coordinates.
"""
from collections import defaultdict
from functools import lru_cache

from a19_repack import check
from a19_repack_rows import DEN
from joint import resolutions


class Overflow(Exception):
    """No conclusion from this operation. Retain the previous bound."""


class Budget:
    """A fixed product cap and a conservative cumulative bin allocation cap."""
    def __init__(self,products=500000,slots=300000):
        self.products = products
        self.slots = slots
        self.work = self.bins = self.peak = 0

    def charge(self,n):
        if self.work+n>self.products:
            raise Overflow('work')
        self.work += n

    def allocate(self,n):
        if self.bins+n>self.slots:
            raise Overflow('space')
        self.bins += n
        self.peak = max(self.peak,n)


def rounded(cert,scale):
    floor,load = cert
    den = 8*DEN
    fee = {x:min(512,(v*scale+den//2)//den) for x,v in load.items()}
    lower = scale*floor-sum(max(0,scale*v-den*fee[x]) for x,v in load.items())
    return max(0,-(-lower//den)),{x:w for x,w in fee.items() if w}


def contains(a,A,b,B):
    """Sufficient for {A >= a} contained in {B >= b}."""
    return sum(max(0,w-B.get(x,0)) for x,w in A.items()) <= a-b


class Problem:
    """Components, a maximal-clade recursion and two compatible maxima."""
    def __init__(self,n,marks,budget):
        self.n = n
        self.nodes = {0:(0,0,None)}
        xs = sorted(marks,key=lambda x:(x.bit_count(),x))
        check(all(1<x.bit_count()<n for x in xs),'improper mark')
        near = [sum(1<<j for j,y in enumerate(xs) if x&y) for x in xs]
        inside = [sum(1<<j for j,y in enumerate(xs) if x!=y and x&y==y) for x in xs]
        self.full = (1<<len(xs))-1

        def build(bits):
            if bits in self.nodes:
                return self.nodes[bits][:2]
            todo,seen = bits&-bits,0
            while todo:
                bit = todo&-todo
                seen |= bit
                todo = (todo|near[bit.bit_length()-1]&bits)&~seen
            if seen!=bits:
                rest = bits^seen
                a,b = build(seen)
                c,d = build(rest)
                u,v = a+c,b+d
                recipe = seen,rest
            else:
                i = bits.bit_length()-1
                skip,kids,away = bits^(1<<i),bits&inside[i],bits&~near[i]
                a,b = build(skip)
                c,d = build(kids)
                e,f = build(away)
                x,y = marks[xs[i]]
                u,v = max(a,c+e+x),max(b,d+f+y)
                recipe = (skip,kids,away,xs[i].bit_count(),x,y,u-a,v-b,u-c-e-x,v-d-f-y)
            budget.allocate(1)
            self.nodes[bits] = u,v,recipe
            return u,v
        self.mx,self.my = build(self.full)


class Polys:
    """Packed contraction count, X deficit and Y deficit with carry guards."""
    def __init__(self,dx,dy,budget):
        self.dx,self.dy = dx,dy
        self.budget = budget
        self.step = 2*dy+1
        self.degree = (2*dx+1)*self.step

    def trimmed(self,poly):
        self.budget.allocate(len(poly))
        return {k:v for k,v in poly.items() if v}

    def multiply(self,p,q):
        self.budget.charge(len(p)*len(q))
        dx,dy,step,degree = self.dx,self.dy,self.step,self.degree
        z = defaultdict(int)
        for i,v in p.items():
            for j,w in q.items():
                k = i+j
                if k%degree//step<=dx and k%step<=dy:
                    z[k] += v*w
        return self.trimmed(z)

    def shift(self,out,p,degree,x,y,sign):
        if x>self.dx or y>self.dy:
            return
        stride,unit = self.degree,self.step
        delta = degree*stride+x*unit+y
        dx,dy = self.dx-x,self.dy-y
        for k,v in p.items():
            if k%stride//unit<=dx and k%unit<=dy:
                out[k+delta] += sign*v

    def local(self,problem):
        def evaluate(size,bits):
            out = defaultdict(int)
            for k,v in poly(bits).items():
                d,t = divmod(k,self.degree)
                check(d<size,'overcontracted')
                out[t] += resolutions(size-d)*v
            check(all(v>=0 for v in out.values()) and sum(out.values())<=resolutions(size),
                  'invalid local tail')
            return self.trimmed(out)

        @lru_cache(maxsize=None)
        def poly(bits):
            if not bits:
                return {0:1}
            recipe = problem.nodes[bits][2]
            if len(recipe)==2:
                return self.multiply(poly(recipe[0]),poly(recipe[1]))
            skip,kids,away,w,x,y,sx,sy,ix,iy = recipe
            out = defaultdict(int)
            if sx<=self.dx and sy<=self.dy:
                self.shift(out,poly(skip),0,sx,sy,1)
            if ix<=self.dx and iy<=self.dy:
                product = self.multiply(evaluate(w,kids),poly(away))
                self.shift(out,product,w-1,ix,iy,1)
                self.shift(out,product,w-1,ix+x,iy+y,-1)
            return self.trimmed(out)
        try:
            return evaluate(problem.n,problem.full)
        finally:
            poly.cache_clear()


def histogram(f,X,Y,budget):
    """Return all prices in the required orthant, including multiplicities."""
    a,A = X
    b,B = Y
    groups = defaultdict(dict)
    for x in sorted(A.keys()|B.keys()):
        v,y = f.locate(x)
        check(y and x not in f.need and y not in groups[v],'invalid mark')
        groups[v][y] = A.get(x,0),B.get(x,0)
    problems = []
    factor = f.total
    for v,z in groups.items():
        n = len(f.parts[v])
        factor,r = divmod(factor,resolutions(n))
        check(not r,'incorrect mandatory factor')
        problems.append(Problem(n,z,budget))
    mx = sum(p.mx for p in problems)
    my = sum(p.my for p in problems)
    if a>mx or b>my:
        return {}
    algebra = Polys(mx-a,my-b,budget)
    out = {0:1}
    for p in problems:
        out = algebra.multiply(out,algebra.local(p))
        if not out:
            return {}
    result = {(mx-k//algebra.step,my-k%algebra.step):factor*v for k,v in out.items()}
    check(all(x>=a and y>=b and v>0 for (x,y),v in result.items())
          and sum(result.values())<=f.total,'bad price tail')
    return result


def scalar(f,X,budget):
    return {x:v for (x,_),v in histogram(f,X,(0,{}),budget).items()}


def cover(ta,tb,ha,hb,hs,budget):
    """Cheapest pair of marginal strips and a diagonal cap, or one tail."""
    from bisect import bisect_left
    def strips(h,t):
        out = []
        paid = 0
        for x in sorted(h):
            out.append((x-t,paid))
            paid += h[x]
        return out
    left,right = strips(ha,ta),strips(hb,tb)
    support = sorted(hs)
    budget.allocate(len(left)+len(right)+2*len(support)+1)
    tail = [0]*(len(support)+1)
    for k in reversed(range(len(support))):
        tail[k] = tail[k+1]+hs[support[k]]
    best = min((sum(ha.values()),-1,0),(sum(hb.values()),0,-1),(tail[0],0,0))
    budget.charge(len(left)*len(right))
    for i,x in left:
        for j,y in right:
            best = min(best,(x+y+tail[bisect_left(support,ta+tb+i+j)],i,j))
    return best
