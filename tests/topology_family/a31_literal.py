"""Small rooted alignments and forced-mark controls against named enumeration."""
from collections import Counter
from itertools import product
from random import Random
from types import SimpleNamespace

from a19_repack import check
from a27_literal import excess
from a29_condition import condition
from a29_signed import partition
from a29_tail import Meter
from a31_grid import pairs, span, validate
from a31_screen import Screen
from b21_distance_literal import trees, clades


def pair_control():
    named = trees(range(4))
    cuts = {t:clades(t)[1]-{15} for t in named}
    stats = Counter()
    rng = Random(3102)
    grid = list(product(range(2), repeat=2))
    controls = list(product(grid, repeat=5))
    controls += [tuple((rng.randrange(4), rng.randrange(4)) for i in range(5)) for z in range(512)]
    for values in controls:
        cols = list(zip(*values, strict=True))
        masks = {i:tuple(sum(1<<j for j, v in enumerate(c) if v == z)
                         for z in sorted(set(c))) for i, c in enumerate(cols)}
        proof = SimpleNamespace(floor={i:len(p)-1 for i, p in masks.items()}, values=lambda sites:values)
        bank = SimpleNamespace(proof=proof, patterns=masks, copies=(0, 1))
        cells, cc, h = pairs(bank)[0, 1]
        scores = {t:tuple(excess(t, c) for c in cols) for t in named}
        check(h == min(map(sum, scores.values())), 'wrong charged grid floor')
        stats['checked'] += 1
        if cc != 1:
            stats['disconnected'] += 1
            continue
        result = span(bank, (0, 1))
        validate(bank, (0, 1), result)
        actual = {(t, z) for t, z in scores.items() if sum(z) == h}
        licensed = {(t, z) for t in named for z, options in result[-1].items()
                    if any(u <= cuts[t] for u in options)}
        check(actual == licensed, 'lost or spurious tight projection')
        if values == ((0, 0), (1, 1), (1, 0), (0, 1), (1, 1)):
            check(len(actual) == 6 and sum(9 in cuts[t] for t, z in actual) == 2, 'lost named tie')
            stats['named'] += 1
    check(stats['named'] and stats['disconnected'], 'missing pair controls')
    print('Four named tips, charged pair grids', dict(stats))


def restrictions():
    rng = Random(3103)
    support = [frozenset(clades(t)[1]-{63}) for t in trees(range(6))]
    universe = sorted(set().union(*support))
    stats = Counter()
    for trial in range(96):
        sample = rng.choice(support)
        own = rng.sample(sorted(sample), 4)
        other = rng.sample(sorted(set(universe)-sample), 12)
        need = frozenset(own[:trial%3])
        ban = frozenset(other[:trial%4])
        a = frozenset([own[2], *other[4:7]])
        b = frozenset([own[3], *other[7:]])
        poly = [(1, 0, need, ban), (-1, 0, need, ban|a), (-1, 0, need, ban|b), (1, 0, need, ban|a|b)]

        def price():
            w = {x:rng.randint(1, 9) for x in rng.sample(universe, 24)}
            return sum(w.get(x, 0) for x in sample), w

        bank = tuple(price() for _ in range(1+trial%3))
        eligible = [t for t in support if need <= t and not ban&t and a&t and b&t
                    and all(sum(w.get(x, 0) for x in t) >= h for h, w in bank)]
        visits = Counter()
        screen = Screen(bank)
        for z, u, v in partition(poly)[1]:
            check(z == 1, 'signed piece in literal control')
            status, _, extra = screen.restrict(u, v|ban)
            witness = condition(u, v|ban, bank, Meter())
            check((status == 'empty') == (witness is None)
                  and (witness is None or u|extra == witness[0]), 'different forced set')
            stats[status] += 1
            stats['forced'] += len(extra)
            if status != 'empty':
                visits.update(t for t in eligible if u|extra <= t and not t&v)
        check(visits == Counter(eligible) and sample in eligible, 'lost or duplicated candidate')
    check(stats['forced'] and stats['empty'], 'vacuous restrictions')
    print('Six named tips, 96 signed groups', dict(stats))


if __name__ == '__main__':
    pair_control()
    restrictions()
