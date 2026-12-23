"""One local factor changes when testing a clade in a signed tree language."""
from collections import defaultdict
from functools import lru_cache
from math import prod
from random import Random

from a19_repack import check, count, crosses
from a23_bans import native
from independent import hierarchy


@lru_cache(maxsize=32768)
def factor(n, bans):
    a = native(n, bans, 0)
    check(a == native(n, bans, 1), "different local counts")
    return a


@lru_cache(maxsize=65536)
def refine(n, bans, x):
    if x in bans:
        return 0
    inner, outer = set(), set()
    for y in bans:
        if not (x & y):
            outer.add(y)
        elif x & y == x:
            outer.add((y ^ x) | (x & -x))
        elif x & y == y:
            inner.add(y)
        # Crossing prohibitions hold automatically.
    d = x.bit_count()
    return factor(d, frozenset(inner)) * factor(n-d+1, frozenset(outer))


class Factors:
    def __init__(self, n, need, ban):
        self.need = need
        self.parts = hierarchy(n, sorted(need | {(1<<n)-1}))
        blocked = defaultdict(set)
        self.args = {}
        check(not need & ban, "contradictory term")
        for y in ban:
            v, x = self.locate(y)
            if x:
                blocked[v].add(x)
        for v, ch in self.parts.items():
            b = frozenset(blocked[v])
            self.args[v] = len(ch), b, factor(len(ch), b)
        self.total = prod(r[-1] for r in self.args.values())

    def locate(self, y):
        v = min(v for v in self.parts if y & v == y)
        x = 0
        for c in self.parts[v]:
            if y & c:
                if y & c != c:
                    return v, 0
                x |= c & -c
        return v, x

    def display(self, y):
        if not self.total or y in self.need:
            return self.total
        v, x = self.locate(y)
        if not x:
            return 0
        n, b, weight = self.args[v]
        return (self.total // weight) * refine(n, b, x)


def margins(terms, targets, mass, n=297):
    factors = [(c, Factors(n, *signs)) for signs, c in terms.items()]
    check(sum(c*f.total for c,f in factors) == mass, "incorrect incoming count")
    result = {x: sum(c*f.display(x) for c,f in factors) for x in targets}
    check(all(0 <= v <= mass for v in result.values()), "invalid marginal")
    return result


if __name__ == "__main__":
    rng = Random(2471)
    cases = 0
    for i in range(512):
        n = 5+i%7
        opts = [x for x in range(1, (1<<n)-1) if x.bit_count() > 1]
        rng.shuffle(opts)
        a = set()
        for x in opts[:i%17]:
            if not any(crosses(x, t) for t in a):
                a.add(x)
        a = frozenset(a)
        b = frozenset(opts[-(i%31+1):])-a
        f = Factors(n, a, b)
        check(f.total == count(n,a,b), "base mismatch")
        for x in opts[:24]:
            check(f.display(x) == count(n,a|{x},b), "refinement mismatch")
            cases += 1
    print("verified", cases, "conditional marginals")
