"""Full integer exposure distribution on a required hierarchy.

A second polynomial index records the sum of the prices displayed.
No Markov inequality or independence between clades is used here.
"""
from functools import lru_cache
from collections import Counter,defaultdict
from a19_repack import check
from joint import resolutions
from a27_partition import moment
from a19_repack_rows import DEN


class TooLarge(Exception):
    """Keep the original exponential bound on a truncated histogram."""


def distribution(n,marks,budget):
    # A packed key d*radix+s records d contractions and s price bits.
    # An entire compatible set uses at most sum(marks.values()) bits.
    xs = tuple(sorted(marks,key=lambda x:(x.bit_count(),x)))
    step = sum(marks.values())+1
    overlap = [sum(1<<j for j,y in enumerate(xs) if x&y) for x in xs]
    inside = [sum(1<<j for j,y in enumerate(xs) if x!=y and x&y==y) for x in xs]
    def multiply(left,right):
        nonlocal budget
        budget -= len(left)*len(right)
        if budget<0:
            raise TooLarge
        out = defaultdict(int)
        for i,v in left.items():
            for j,u in right.items():
                out[i+j] += v*u
        return {k:v for k,v in out.items() if v}

    def evaluate(size,bits):
        out = Counter()
        for k,v in poly(bits).items():
            degree,price = divmod(k,step)
            check(degree<size,'overcontracted')
            out[price] += resolutions(size-degree)*v
        check(all(v>=0 for v in out.values()) and sum(out.values())==resolutions(size),
              'invalid exposure distribution')
        return {k:v for k,v in out.items() if v}

    @lru_cache(maxsize=None)
    def poly(bits):
        if not bits:
            return {0:1}
        todo,seen = bits&-bits,0
        while todo:
            b = todo&-todo
            seen |= b
            todo = (todo|overlap[b.bit_length()-1]&bits)&~seen
        if bits!=seen:
            return multiply(poly(seen),poly(bits^seen))
        i = bits.bit_length()-1
        x = xs[i]
        shifts = evaluate(x.bit_count(),bits&inside[i])
        rest = poly(bits&~overlap[i])
        collapsed = multiply(shifts,rest)
        ans = defaultdict(int,poly(bits^(1<<i)))
        offset = step*(x.bit_count()-1)
        for k,v in collapsed.items():
            ans[k+offset+marks[x]] += v
            ans[k+offset] -= v
        return {k:v for k,v in ans.items() if v}

    try:
        return evaluate(n,(1<<len(xs))-1)
    finally:
        poly.cache_clear()


def full(f,prices):
    groups = defaultdict(dict)
    for x,w in prices.items():
        check(0<w<=512 and x not in f.need,'invalid positive fee')
        v,y = f.locate(x)
        check(y and y not in groups[v],'clade has no unique projection')
        groups[v][y] = w
    hist = {0:1}
    for v,ch in f.parts.items():
        inside = distribution(len(ch),groups[v],500000)
        after = Counter()
        for a,b in hist.items():
            for k,n in inside.items():
                after[a+k] += b*n
        hist = after
    check(sum(hist.values())==f.total and sum(n<<k for k,n in hist.items())==moment(f,prices),
          'incorrect full moment')
    return hist


def limit(f,cert,scale):
    floor,load = cert
    den = 8*DEN
    fees = {x:min(512,(v*scale+den//2)//den) for x,v in load.items()}
    lower = scale*floor-sum(max(0,scale*v-den*fees[x]) for x,v in load.items())
    threshold = max(0,-(-lower//den))
    prices = {x:v for x,v in fees.items() if v}
    if threshold>sum(prices.values()):
        return threshold,0,0
    hist = full(f,prices)
    return threshold,max(hist),sum(n for v,n in hist.items() if v>=threshold)
