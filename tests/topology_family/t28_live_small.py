"""Literal controls for prices, counts and all single-withdrawal repairs."""
from itertools import combinations
from random import Random
from types import SimpleNamespace

from a13_response_junction import Fitch
from a15_founder import check
from t18_small import families, cost
from t28_live_open import Surface, flags_for, rank


def test():
    pool = families(31)
    rng = Random(53473)
    queries = strict = dropped = 0
    for trial in range(40):
        columns = [[rng.randrange(4) for _ in range(6)] for i in range(5)]
        f = Fitch([[1 << x for x in col] for col in columns])
        e = SimpleNamespace(columns=columns, n=5, full=31, fitch=f,
                            tips={m: SimpleNamespace(profile=p) for m,p in f.leaves.items() if m})
        base = frozenset.union(*rng.sample(pool, 3))
        bank = frozenset.union(*rng.sample(pool, 2))
        flags = flags_for(base, bank)
        # Simulate one donor releasing one or more already paid rights.
        if trial % 2:
            base |= rng.choice(pool)
        cap = 1 + trial % 5
        s = Surface(e, base, bank, flags, cap)
        valid = [(cost(t, columns), s.mask(t-base)) for t in pool if t <= base | bank]
        prices = {}
        for k in range(cap+1):
            for rules in combinations(sorted(bank-base), k):
                x = s.mask(rules)
                scores = [p for p, mask in valid if mask & x == mask]
                best = min(scores)
                prices[x] = best, scores.count(best)
                check(s.value(x) == prices[x], 'literal purchase')
                check(s.singles(x) == sum(p == best and mask & x == mask and mask.bit_count() == 1
                                          for p, mask in valid), 'singletons')
        for x in prices:
            for d in (0, 1):
                y = s.fix(x, d)
                ref = min((rank(v), (x & ~a).bit_count(), (a & ~x).bit_count(), a)
                          for a, v in prices.items() if (x & ~a).bit_count() <= d)
                check(y == ref[-1], 'literal repair')
                queries += 1
                strict += prices[y][0] < prices[x][0]
                dropped += bool(x & ~y)
    check(strict and dropped, 'degenerate controls')
    print('T28 literal repairs', queries, 'strict', strict, 'drops', dropped)


if __name__ == '__main__':
    test()
