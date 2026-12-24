"""A weighted partition sum on mandatory clade hierarchies.

Each marked clade x displayed by the tree contributes a multiplicative
factor 2**fee[x]. All tips are named and binary children are unordered.
"""
from functools import lru_cache
from collections import defaultdict
from a19_repack import check
from a24_volume import Factors
from joint import resolutions


def local(n,prices,fixed):
    # Evaluate the expansion over compatible subsets of marks. A selected
    # maximal clade contributes its interior factor and contracts to one tip.
    masks = tuple(sorted(prices,key=lambda x:(x.bit_count(),x)))
    m = len(masks)
    width = [x.bit_count() for x in masks]
    fees = [(1<<prices[x])-1 for x in masks]
    near = [sum(1<<j for j,y in enumerate(masks) if x&y) for x in masks]
    inside = [sum(1<<j for j,y in enumerate(masks) if x!=y and x&y==y) for x in masks]
    check(all(1<w<n for w in width),'improper local mark')
    def evaluate(size,bits):
        return sum(resolutions(size-d)*v for d,v in dp(bits))

    @lru_cache(maxsize=None)
    def dp(bits):
        if not bits:
            return ((0,1),)
        seen = 0
        todo = bits & -bits
        while todo:
            b = todo & -todo
            seen |= b
            todo = (todo | (near[b.bit_length()-1]&bits)) & ~seen
        if seen!=bits:
            out = defaultdict(int)
            for i,u in dp(seen):
                for j,v in dp(bits^seen):
                    out[i+j] += u*v
        else:
            if fixed:
                # The maximal marks form a disjoint antichain. Sum all
                # their interiors independently before choosing the antichain.
                p = max((i for i in range(m) if bits>>i&1),
                        key=lambda i:(bits&near[i]).bit_count())
                w = coeff[p]
            else:
                p = bits.bit_length()-1
                w = fees[p]*evaluate(width[p],bits&inside[p])
            out = dict(dp(bits^(1<<p)))
            for d,c in dp(bits&~near[p]):
                j = d+width[p]-1
                out[j] = out.get(j,0)+w*c
        return tuple(sorted(out.items()))

    coeff = []
    if fixed:
        for i in range(m):
            coeff.append(fees[i]*evaluate(width[i],inside[i]))
    total = evaluate(n,(1<<m)-1)
    dp.cache_clear()
    return total


def moment(f,prices):
    # Bans are relaxed here only. The lower price used the original signs.
    groups = defaultdict(dict)
    for x,w in prices.items():
        check(0<w<=1024 and x not in f.need,'invalid positive fee')
        v,y = f.locate(x)
        check(y and y not in groups[v],'clade has no unique projection')
        groups[v][y] = w
    total = f.total
    for v,z in groups.items():
        n = len(f.parts[v])
        s = local(n,z,True)
        check(s==local(n,z,False) and s>=resolutions(n),'disputed moment')
        total,r = divmod(total,resolutions(n))
        check(r==0,'indivisible node')
        total *= s
    return total
