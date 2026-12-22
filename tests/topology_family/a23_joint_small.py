#!/usr/bin/env python3
"""Literal mixed grants and independent finite tariff controls."""
from collections import Counter
from itertools import product
from random import Random

from a19_d2_small import all_trees, literal
from a20_d2_once import setup
from a23_joint_mixed import mixed_sites, refine
from a23_joint_prices import price, recover, splice, tighten, transport, verify
from optimal import check


def reject(reason, call):
    try:
        call()
    except AssertionError as error:
        check(str(error) == reason, 'incorrect rejection')
    else:
        raise AssertionError('bad witness accepted')


def mixed():
    # The seventh branch contains tips 6 and 7 with opposite known colors.
    # Eight is the exterior. Tips 4 and 5 offer either state.
    row = dict(parts=[(255, [1, 2, 4, 8, 16, 32, 192]), (192, [64, 128])],
               events=[(255, []), (192, [])],
               probes=[[1, [1, 1, 2, 2, 3, 3, 1, 2, 1], []]], target=1)
    color, x, y, both, options = mixed_sites(row, 255)[1]
    check(both == 64 and len(options) == 8 and color == 1, 'wrong mixed character')
    new = refine(row, 255, [1])
    check(new['target'] == 2 and len(setup(new)[255][2]) == 8, 'wrong grant')
    reject('missing mixed character', lambda: refine(new, 255, [1]))

    def expand(t):
        if isinstance(t, int):
            return (6, 7) if t == 6 else t
        return expand(t[0]), expand(t[1])

    old, shifted = Counter(), Counter()
    truth = [Counter(), Counter()]
    credited = multiple = 0
    for tree in all_trees(127, set()):
        cuts = set()
        score, _, _ = literal((expand(tree), 8), 1+2+64+256, 4+8+128, cuts)
        projected, _, _ = literal((tree, 7), x, y, set())
        event = int(bool(set(options) & cuts))
        credited += event
        multiple += len(set(options) & cuts) > 1
        check(score == 1+projected and event == (projected == 1) and score >= 3-event,
              'invalid mixed lower bound')
        c = len(cuts & {3, 12, 15, 60, 63})
        p = max(0, literal(tree, 56, 71, set())[0]-2)
        old[c, p] += 1
        shifted[c+event, p] += 1
        truth[event][c, p] += 1
    check(multiple and 0 < credited < 10395 and sum(old.values()) == 10395, 'empty mixed control')
    check(recover(old, shifted, 6, 2) == tuple(truth), 'missed a conditional count')
    for c in range(7):
        bound = transport({'12': (2, old)}, c, 1)['12']
        check(all(shifted[c, p] <= bound[p] for p in range(3)), 'missed predecessor')
    reject('negative shifted component', lambda: recover(Counter(), Counter({(0, 0): 1}), 1, 1))
    print('verified 10395 literal resolutions,', credited, 'mixed grants,', multiple, 'multiple cuts')


def tariffs():
    rng = Random(48601)
    population = {p: rng.randint(1, 1000) for p in product(range(5), repeat=5)}
    names = ('1', '2', '3', '4', '5', '12', '23', '34', '15')
    tables = {}
    for pair in names:
        counts = Counter()
        for row, w in population.items():
            counts[sum(row[int(i)-1] for i in pair)] += w
        tables[pair] = [counts[h] for h in range(5)]
    for s in range(12):
        exact = sum(w for p, w in population.items() if sum(p) <= s)
        bound, d, terms = price(tables, s)
        check(exact <= bound <= price(tables, s, 1)[0], 'bad tariff comparison')
        for p in population:
            if sum(p) <= s:
                paid = sum(min(d, max(0, h-sum(p[int(i)-1] for i in k))) for k, h in terms)
                check(paid >= d, 'uncovered affordable vector')
    reject('repeated mark', lambda: verify(tables, 0, (1, 1, [('12', 1), ('23', 1)])))
    reject('insufficient threshold', lambda: verify(tables, 2, (1, 1, [('12', 2)])))
    reject('bad tariff objective', lambda: verify(tables, 1, (0, 1, [('12', 2)])))
    before = {'12': [5, 6]}
    tighten(before, {'12': [8, 3, 2]})
    check(before == {'12': [5, 3, 2]}, 'different capacity')
    check(splice([4, 7, 2], {0: 1, 1: 2, 2: 5}) == (5, 2), 'incorrect splice')
    print('verified 3125 cost tuples at 12 budgets and five rejected mutations')


if __name__ == '__main__':
    mixed()
    tariffs()
