"""An exact exponential sum on a signed child function with optional additional signs."""
from collections import defaultdict
from functools import lru_cache

from a19_repack import check
from a24_volume import Factors
from a31_grid import compatible
from joint import resolutions


class Stop(Exception):
    pass


def local(n, bans, price, work, reverse):
    # At a mark the polynomial multiplier is -1 if forbidden, 2^price-1
    # if payable and 0 otherwise. One extra selector bit switches the
    # coefficient from positive to forbidden for marks that can be either.
    xs = sorted(set(price).union(*bans), key=lambda x:(x.bit_count(),-x if reverse else x))
    check(all(1<x.bit_count()<n for x in xs),'bad local mark')
    labels = {x:1<<i for i,x in enumerate(xs)}
    scores = [(1<<price.get(x,0))-1 for x in xs]
    overlap = [sum(labels[y] for y in xs if x&y) for x in xs]
    inside = [sum(labels[y] for y in xs if y!=x and x&y==y) for x in xs]
    widths = [x.bit_count() for x in xs]

    @lru_cache(maxsize=25000)
    def poly(bits,blocked):
        if not bits:
            return ((0,1),)
        i = bits.bit_length()-1
        if reverse:
            part = 0
            todo = bits & -bits
            while todo:
                b = todo&-todo
                part |= b
                todo = (todo|overlap[b.bit_length()-1]&bits)&~part
        else:
            part = 0
            todo = 1<<i
            while todo:
                b = todo&-todo
                part |= b
                todo = (todo|overlap[b.bit_length()-1]&bits)&~part
        r = defaultdict(int)
        if part!=bits:
            left = poly(part,blocked&part)
            right = poly(bits^part,blocked&~part)
            for x,u in left:
                for y,v in right:
                    r[x+y] += u*v
            work[0] += len(left)*len(right)
        else:
            z = 1<<i
            r.update(poly(bits^z,blocked&~z))
            inner = inside[i]&bits
            amount = evaluate(widths[i],inner,inner&blocked)
            amount *= -1 if blocked&z else scores[i]
            rest = bits&~overlap[i]
            outer = poly(rest,blocked&rest)
            for degree,value in outer:
                r[degree+widths[i]-1] += amount*value
            work[0] += len(outer)
        work[1] += len(r)
        if work[0]>500000 or work[1]>200000:
            raise Stop
        return tuple(sorted((k,v) for k,v in r.items() if v))

    @lru_cache(maxsize=4000)
    def evaluate(size,bits,blocked):
        return sum(resolutions(size-k)*v for k,v in poly(bits,blocked))

    fixed = sum(labels[x] for x in price)
    try:
        values = []
        for taboo in bans:
            bits = sum(labels[x] for x in taboo)
            values.append(evaluate(n,bits|fixed,bits))
        return values
    finally:
        evaluate.cache_clear()
        poly.cache_clear()


def signed(n,terms,need,ban,weights,reverse=False):
    """Terms share an original hierarchy. Include any extra signed decisions."""
    check(compatible(need,need) and not need&ban,'contradictory hierarchy')
    f = Factors(n,need,frozenset())
    rows = []
    for z,_,u,v in terms:
        check(u<=need,'missing terms')
        if not need&v:
            rows.append((z,v|ban))
    m = len(rows)
    if not m:
        return 0,[0,0]
    groups = defaultdict(lambda:([set() for _ in rows],{}))
    for j,(z,v) in enumerate(rows):
        for x in v:
            center,t = f.locate(x)
            if t:
                groups[center][0][j].add(t)
    certain = 0
    for x,w in weights.items():
        check(0<w<=1024,'foreign fee')
        if x in need:
            certain += w
        else:
            center,t = f.locate(x)
            if t:
                check(t not in groups[center][1],'duplicate fee')
                groups[center][1][t] = w
    total = [f.total]*m
    work = [0,0]
    for center,(bans,price) in sorted(groups.items()):
        size = len(f.parts[center])
        for j,value in enumerate(local(size,bans,price,work,reverse)):
            q,r = divmod(total[j],resolutions(size))
            check(not r and value>=0,'wrong local volume')
            total[j] = q*value
    ans = sum(z*v for (z,_),v in zip(rows,total,strict=True))
    check(ans>=0,'negative weighted indicator')
    return ans<<certain,work
