"""Offline restricted mark moments on d6 boxes 3, 4, 6 and 7.

python3 -B tests/topology_family/a17_marked_joint.py RUN OUTPUT [--data DATA]
RUN holds the two native A17 arms checked with a17_marked.py.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from itertools import accumulate, combinations
from math import comb
from pathlib import Path

from a17_marked import BASES, ROOT, bound, cases, check, explanations, f, pin, ratio, read, table
from a17_marked_pilot import binary, distribution
from a15_marked_oracle import sides, trees


@cache
def root(signature):
    a, b, n = signature
    lifts, rem = divmod(f(n), f(a + b))
    check(not rem, 'nonintegral restriction')
    return tuple((u, j, q * lifts) for u, j, q in distribution(a, b))


@cache
def constrained(center, branches):
    """Unrooted resolutions displaying one or two chosen disjoint sides."""
    a, b, n = center
    stem = 1 if a else 2 if b else 3
    # Root at any one central tip. Count two selected rooted subtrees
    # independently, then insert their messages as two additional tips.
    mixtures = Counter({(a - (stem == 1), b - (stem == 2), 0): 1})
    for side in branches:
        fresh = Counter()
        for u, i, p in root(side):
            for (x, y, j), q in mixtures.items():
                fresh[x + (u == 1), y + (u == 2), i + j] += p * q
        mixtures = fresh
    scores = [0] * (1 + (n + sum(t[-1] for t in branches)) // 2)
    for (x, y, i), p in mixtures.items():
        for u, j, q in root((x, y, n - 1 + len(branches))):
            scores[i + j + int(not u & stem)] += p * q
    return tuple(accumulate(scores))


def choices(edges, full):
    """One or two chosen marks, including pairs on the same edge."""
    for x, u in edges.items():
        yield 1, (x,), u
        if u > 1:
            yield 2, (x,), comb(u, 2)
    for (x, u), (y, v) in combinations(edges.items(), 2):
        if x & y:
            if x & y == x:
                y ^= full
            elif x & y == y:
                x ^= full
            else:
                continue
        check(not x & y and x | y != full, 'inconsistent sides')
        yield 2, (x, y), u * v


def moments(pairs, n, red, blue):
    """Cumulative first two binomial moments restricted to a binary cost."""
    full = (1 << n) - 1

    def sig(side):
        return (side & red).bit_count(), (side & blue).bit_count(), side.bit_count()

    totals = [[0] * (n // 2 + 1) for _ in range(2)]
    for degree, branches, multiplicity in pairs:
        free = full ^ sum(branches)
        freq = constrained(sig(free), tuple(sorted(map(sig, branches))))
        for j, count in enumerate(freq):
            totals[degree - 1][j] += count * multiplicity
    return totals


def tiny():
    """Direct weighted marked counts on every labelled seven-tip tree."""
    n = 7
    full = (1 << n) - 1
    edges = Counter({3: 3, 7: 2, 6: 1, 24: 2, 30: 1})
    pairs = list(choices(edges, full))
    for red, blue in ((7, 120), (13, 98), (26, 33), (9, 64)):
        @cache
        def price(t, parent):
            if isinstance(t, int):
                return int(bool(t & (blue if parent == 1 else red)))
            return min((u != parent) + price(t[0], u) + price(t[1], u) for u in (1, 2))

        exact = [[0] * 4 for _ in range(2)]
        for t in trees(63):
            w = sum(edges[x] for x in sides(t)[1])
            score = min(price(t, u) + price(64, u) for u in (1, 2))
            exact[0][score] += w
            exact[1][score] += comb(w, 2)
        price.cache_clear()
        check([list(accumulate(v)) for v in exact] == moments(pairs, n, red, blue),
              'literal marked moments disagree')


def panel(case, row):
    b, c, a15, marks, _, parts, columns, bans = case
    hist = list(map(int, marks['histogram'].split(',')))
    total = sum(hist)
    excess = list(map(int, marks['excess'].split(',')))
    check(len(parts) == 1, 'expected a star')
    n = int(a15['ports']) + 1
    check(next(iter(parts.values())) == [1 << i for i in range(n - 1)], 'unexpected slot order')
    full = (1 << n) - 1
    edges = Counter()
    for states in columns.values():
        for _, x in explanations(states, parts, bans)[0]:
            edges[x if x < 1 << (n - 1) else x ^ full] += 1
    check(len(edges) == int(a15['edges']), 'changed edge count')
    pairs = list(choices(edges, full))
    m1, m2 = map(int, marks['moments'].split(',')[1:3])
    active = []
    for states in columns.values():
        colors = [sum(1 << i for i, t in enumerate(states) if t == u) for u in BASES]
        colors = [t for t in colors if t.bit_count() >= 8]
        rates = binary(parts, states, total)
        if len(colors) < 2:
            active.extend((v, None, None) for v in rates[2:] if v < total)
            continue
        one, two = moments(pairs, n, *colors)
        check((one[-1], two[-1]) == (m1, m2), 'inconsistent restricted moments')
        active.extend(zip(rates[2:], one[2:], two[2:], strict=True))

    k = int(a15['base']) + int(a15['questions']) - 853
    best = [0] * 3
    for d, mass in enumerate(excess):
        floor = k + d
        check(floor >= 2, 'insufficient marks')
        volumes = [[], [], []]
        for v, m, q in active:
            a = min(v, m // floor) if m is not None else v
            z = min(a, q // comb(floor, 2)) if q is not None else a
            for i, size in enumerate((v, a, z)):
                if size < total:
                    volumes[i].append(size)
        for i, group in enumerate(volumes):
            best[i] += mass * bound(hist, floor, group)[0]
    prior = int(row['best'])
    ways = int(row['ways'])
    return [ways * v for v in [prior, *(min(x, prior) for x in best)]]


def analyze(mode, run, data):
    native = run / mode
    prior, _, baseline = pin(data, mode, native)
    subset = []
    for case, row in zip(cases(data, prior, with_bans=True), read(native, 'exact-bounds.tsv')):
        box, cls = case[:2]
        check((box, cls) == (int(row['box']), int(row['class'])), 'changed row')
        if box > 7:
            break
        if box in (3, 4, 6, 7):
            vals = panel(case, row)
            check(vals == sorted(vals, reverse=True), 'unexpected regression')
            subset.append(vals)
    check(len(subset) == 6, 'changed subset')
    original, binary_total, first, second = map(sum, zip(*subset, strict=True))
    reference = next(r for r in read(ROOT / 'publication/A17-B17', 'd6-capacity-pilot.tsv')
                     if r['mode'] == mode)
    check(int(reference['native']) == baseline, 'changed baseline')
    mixed = int(reference['full']) - binary_total + second
    return (mode, original, binary_total, first, second, baseline - original + second,
            mixed, ratio(mixed, baseline))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    tiny()
    results = []
    for mode in ('reroot', 'palette'):
        results.append(analyze(mode, args.run, args.data))
        print(results[-1])
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / 'd6-capacity-joint.tsv',
          'mode subset_native subset_binary subset_first subset_second native_other '
          'pilot_other fraction_native', results)
