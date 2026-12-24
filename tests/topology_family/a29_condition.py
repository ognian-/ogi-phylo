"""Reduce a signed tail by exact maximum-price implications before counting."""
from functools import lru_cache

from a19_repack import crosses


def condition(need,ban,prices,bill):
    # Subtract mandatory clades and ignore impossible marks. Every surviving
    # crossing-free set can occur together in some refinement before bans.
    active = set().union(*(w.keys() for t,w in prices))-need-ban
    xs = sorted(x for x in active if not any(crosses(x,y) for y in need))
    weights = [tuple(w.get(x,0) for t,w in prices) for x in xs]
    target = tuple(t-sum(w.get(x,0) for x in need) for t,w in prices)
    axes = [tuple(i for i in range(len(prices)) if j>>i&1) for j in range(1,1<<len(prices))]
    def expand(v):
        return tuple(sum(v[i] for i in ids) for ids in axes)
    goal = expand(target)
    extra = [expand(w) for w in weights]
    conflict = [sum(1<<j for j,y in enumerate(xs) if crosses(x,y)) for x in xs]

    @lru_cache(maxsize=None)
    def bound(bits):
        if not bits:
            return (0,)*len(goal)
        bill.allocate(1)
        idx = bits.bit_length()-1
        rem = bits^(1<<idx)
        taken = tuple(a+b for a,b in zip(extra[idx],bound(rem&~conflict[idx]),strict=True))
        if not rem&conflict[idx]:
            return taken
        return tuple(map(max,taken,bound(rem)))

    def short(left,right):
        return any(x<y for x,y in zip(left,right,strict=True))

    bits = (1<<len(xs))-1
    forced = set()
    try:
        # Force any mark whose omission makes a reading impossible. Delete
        # a fee if no accepted tree can display its mark. All fees are
        # nonnegative, so removing that fee cannot add a hit.
        while True:
            if short(bound(bits),goal):
                return None
            before = bits
            todo = bits
            while todo:
                bit = todo&-todo
                todo ^= bit
                j = bit.bit_length()-1
                rem = bits^bit
                if short(bound(rem),goal):
                    forced.add(xs[j])
                    target = tuple(x-y for x,y in zip(target,weights[j],strict=True))
                    goal = expand(target)
                    bits = rem&~conflict[j]
                    break
                deficit = tuple(x-y for x,y in zip(goal,extra[j],strict=True))
                if short(bound(rem&~conflict[j]),deficit):
                    bits = rem
            if before==bits:
                break
        need = need|forced
        keep = set()
        for x in sorted(ban):
            if any(crosses(x,y) for y in need):
                continue
            possible = sum(1<<j for j,y in enumerate(xs) if bits>>j&1 and not crosses(x,y))
            if not short(bound(possible),goal):
                keep.add(x)
        slim = tuple((max(0,t),{x:w[x] for j,x in enumerate(xs) if bits>>j&1 and x in w})
                     for t,(_,w) in zip(target,prices,strict=True) if t>0)
        return frozenset(need),frozenset(keep),slim or ((0,{}),)
    finally:
        bound.cache_clear()
