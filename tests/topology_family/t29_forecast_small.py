"""Independent finite-tree test of the additive refill and sampled release forecast."""
from collections import Counter
from itertools import combinations
from random import Random
from types import SimpleNamespace

from a13_response_junction import Fitch
from a15_founder import check
from t18_small import families, cost
from t28_live_open import Surface, flags_for


def tiny():
    rng = Random(54101)
    trees = families(31)
    verified = Counter()
    for _ in range(24):
        cols = [[rng.randrange(4) for _ in range(6)] for i in range(5)]
        f = Fitch([[1 << c for c in col] for col in cols])
        e = SimpleNamespace(columns=cols, n=5, full=31, fitch=f,
                            tips={m: SimpleNamespace(profile=p) for m,p in f.leaves.items() if m})
        menu = frozenset.union(*rng.sample(trees, 3))
        bank = frozenset.union(*rng.sample(trees, 2))
        flags = flags_for(menu, bank)
        ledger = {t: cost(t, cols) for t in trees}
        origin = Surface(e, menu, bank, flags, 4)
        rights = origin.decode(origin.fix())
        occupied = menu | rights
        p = min(v for t, v in ledger.items() if t <= occupied)
        winners = [t for t, v in ledger.items() if v == p and t <= occupied]
        for donation in (rng.choice(winners), rng.choice(trees)):
            free = donation & rights
            for extra in (frozenset(), donation-occupied):
                base = occupied | extra
                s = Surface(e, base, bank, flags, 5)
                for released in (frozenset(), free):
                    cap = 5-len(rights-released)
                    new = bank-base
                    best = (float('inf'), 0)
                    for d in range(cap+1):
                        for v in combinations(sorted(new), d):
                            allowed = base | set(v)
                            actual = [q for t, q in ledger.items() if t <= allowed]
                            q = min(actual)
                            best = min(best, (q, -actual.count(q)))
                    q, n = s.value(s.fix(cap=cap))
                    check(best == (q, -n), 'literal grant decomposition')
                    verified['checks'] += 1
                    verified['strict'] += q < p
                    verified['fresh'] += bool(extra)
                    verified['release'] += bool(released)
    check(all(verified[k] for k in ('strict', 'fresh', 'release')), 'degenerate grant tests')
    print('T29 literal component optima', dict(verified), flush=True)


if __name__ == '__main__':
    tiny()
