"""Exhaustive five-tip validation of the frozen T30 screen and its fees."""
from collections import Counter
from itertools import combinations
from random import Random

from a13_response_junction import Fitch
from a15_founder import Experiment, Node, check
from t18_small import families, cost
from t19_replan import literal_tree
from t24_predict import distribution
from t30_forecast import choose, fees, openings, screen


def tiny():
    from t30_live_open import decisions
    from t30_live_report import validate_decisions

    rng = Random(55101)
    trees = families(31)
    verified = Counter()
    for g in range(72):
        cols = [[rng.randrange(3) for _ in range(6)] for i in range(1+g%5)]
        e = Experiment.__new__(Experiment)
        e.columns, e.n, e.full, e.work = cols, 5, 31, Counter()
        e.fitch = Fitch([[1 << c for c in col] for col in cols])
        e.tips = {m: Node(m, profile, 0, bytes([m]))
                  for m, profile in e.fitch.leaves.items() if m}
        menu = frozenset.union(*rng.sample(trees, 3))
        bank = frozenset.union(*rng.sample(trees, 2))
        surface, pair = openings(e, menu, bank)
        rights = sorted(bank-menu)
        ledger = {t: cost(t, cols) for t in trees if t <= menu | bank}
        opt = {}
        for size in range(5):
            for subset in combinations(range(len(rights)), size):
                m = sum(1 << i for i in subset)
                legal = menu | {rights[i] for i in subset}
                vals = [v for t, v in ledger.items() if t <= legal]
                p = min(vals)
                opt[m] = (p, -vals.count(p), size)
                verified['purchases'] += 1
        expected = min(opt.values())
        check(pair == sorted(k for k, v in opt.items() if v == expected)[:2], 'different literal pair')
        q = screen(e, g, 0, 0, menu, surface, pair)
        actual = []
        for mask, row in zip(pair, q, strict=True):
            grant = surface.decode(mask)
            legal = menu | grant
            p, n, build, _ = distribution(e, legal)
            all_winners = {t for t, v in ledger.items() if t <= legal and v == p}
            check((p, -n) == expected[:2] and all_winners ==
                  {literal_tree(build(j)) for j in range(n)}, 'incorrect rank population')
            used = literal_tree(build(row['rank'])) & grant
            check(row['released'] == len(used) and surface.decode(int(row['used'], 16)) == used,
                  'wrong release prediction')
            actual.append(len(used))
            verified['winners'] += n
        best = int(len(pair) == 2 and actual[1] > actual[0])
        check(choose(q) == best, 'wrong release decision')
        for reuse in (False, True):
            fee = (0, 0, 0) if len(pair) == 1 else (
                q[0]['sample'] + q[1]['sample'], 6*expected[2]+1, q[best]['sample'] if reuse else 0)
            check(fees(q, reuse) == fee, 'wrong grant credit')
        verified['pairs' if len(pair) == 2 else 'singletons'] += 1
    for a in range(5):
        for b in range(5):
            check(choose([{'released': a}, {'released': b}]) == int(b > a), 'comparison order')
    # The transfer policy must not claim the other replicate's draw credit.
    offers = {(0,0,i): [dict(name=name, released=int(i == j), used=format(int(i == j) << j, 'x'),
                              sample=21+j, probes=3, mask=1 << j)
                        for j, name in enumerate('ab')] for i in range(2)}
    data = [{k: str(v) for k,v in r.items()} for r in decisions(0,0,list(offers.values()))]
    validate_decisions(data, offers)
    for who, change in [('transfer', {'credit': '21'}), ('release', {'selected': 'b'}),
                        ('first', {'screen': '1'})]:
        bad = [r | change if r['method'] == who and r['replicate'] == '0' else r for r in data]
        try:
            validate_decisions(bad, offers)
        except AssertionError:
            verified['rejected'] += 1
        else:
            raise AssertionError('damaged screening decision accepted')
    check(verified['pairs'] and verified['singletons'], 'missing screen regimes')
    print('T30 literal', dict(verified), flush=True)


if __name__ == '__main__':
    tiny()
