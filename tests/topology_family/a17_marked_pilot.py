"""Offline d6 binary-character capacity pilot after a17_marked.py.

python3 -B tests/topology_family/a17_marked_pilot.py RUN OUTPUT [--data DATA]
RUN holds the two verified native A17 arms. No native command uses this refinement.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from itertools import accumulate, product
from math import comb, prod
from pathlib import Path

from a15_marked_oracle import check, f, sides, trees
from a17_marked import ROOT, bound, cases, pin, ratio, read, table


@cache
def distribution(a, b):
    """(mask, score, multiplicity) on a+b named terminals, rooted at the stem."""
    if a == 0 or b == 0:
        return ((1 if a else 2 if b else 3, 0, f(a + b)),)
    counts = Counter()
    for x in range(1, a + 1):
        for y in range(b + 1):
            if x == a and y == b:
                continue
            # One distinguished red terminal orients this split.
            ways = comb(a - 1, x - 1) * comb(b, y)
            for u, i, p in distribution(x, y):
                for v, j, q in distribution(a - x, b - y):
                    counts[u & v or u | v, i + j + int(not u & v)] += ways * p * q
    check(sum(counts.values()) == f(a + b), 'bad binary root table')
    return tuple((u, j, p) for (u, j), p in counts.items())


def curve(parts, masks):
    """Exact binary cumulative frequencies on the unrestricted hierarchy."""
    local = {}
    for node in sorted(parts, key=int.bit_count):
        children = parts[node]
        tips = [masks[c.bit_length() - 1] for c in children if c.bit_count() == 1]
        mixtures = Counter({(tips.count(1), tips.count(2), 0): 1})
        for child in children:
            if child.bit_count() > 1:
                fresh = Counter()
                for (u, i), p in local[child].items():
                    for (a, b, j), q in mixtures.items():
                        fresh[a + (u == 1), b + (u == 2), i + j] += p * q
                mixtures = fresh

        local[node] = out = Counter()
        for (a, b, i), p in mixtures.items():
            # Dropping unconstrained messages preserves root mask and score.
            lifts, rem = divmod(f(len(children)), f(a + b))
            check(not rem, 'nonintegral binary lift')
            for u, j, q in distribution(a, b):
                out[u, i + j] += p * q * lifts

    costs = [0] * (len(masks) // 2 + 1)
    for (u, i), p in local[(1 << (len(masks) - 1)) - 1].items():
        costs[i + int(not u & masks[-1])] += p
    check(sum(costs) == prod(f(len(children)) for children in parts.values()), 'curve lost mass')
    return list(accumulate(costs))


def binary(parts, states, total):
    """Each of seven two-color quotients gives a necessary event per threshold."""
    best = [total] * (len(states) // 2 + 1)
    for split in range(1, 8):
        masks = tuple(int(bool(s & split)) + 2 * bool(s & (15 ^ split)) for s in states)
        if min(masks.count(1), masks.count(2)) <= 2:
            continue
        best = list(map(min, best, curve(parts, masks)))
    check(best[-1] == total, 'wrong upper endpoint')
    return best


def tiny():
    """Compare every possible assignment with Sankoff on literal named trees."""
    seen = 0
    for parts in ({31: (1, 2, 4, 8, 16)},
                  {31: (3, 4, 24), 3: (1, 2), 24: (8, 16)},
                  {31: (7, 8, 16), 7: (1, 2, 4)}):
        roots = [r for r in trees(31) if set(parts) <= set(sides(r)[1])]
        for masks in product((1, 2, 3), repeat=6):
            @cache
            def price(t, parent):
                if isinstance(t, int):
                    return int(not masks[t.bit_length() - 1] & parent)
                return min((u != parent) + price(t[0], u) + price(t[1], u) for u in (1, 2))

            exact = [0] * 4
            for r in roots:
                exact[min(price(r, u) for u in (1, 2) if u & masks[-1])] += 1
            price.cache_clear()
            check(list(accumulate(exact)) == curve(parts, masks), 'wrong binary histogram')
            seen += 1
    return seen


def pilot(mode, run, data):
    native = run / mode
    prior, _, baseline = pin(data, mode, native)
    boxes = {}
    for case, detail, row in zip(cases(data, prior), read(native, 'exact-marks.tsv'),
                                 read(native, 'exact-bounds.tsv'), strict=True):
        b, c, a15, marks, _, parts, columns = case
        check((b, c) == (int(row['box']), int(row['class'])) ==
              (int(detail['box']), int(detail['class'])), 'changed row')
        hist = list(map(int, marks['histogram'].split(',')))
        excess = list(map(int, marks['excess'].split(',')))
        total = sum(hist)
        old = dict(tuple(map(int, item.split('='))) for item in detail['projections'].split(',') if item)
        levels = [[] for _ in range(4)]
        for site, states in columns.items():
            counts = binary(parts, states, total)
            check(counts[2] <= old.get(site, total), 'weaker binary projection')
            for j, v in enumerate(counts[2:]):
                if v < total:
                    levels[min(j, 3)].append(v)
        k = int(a15['base']) + int(a15['questions']) - 853
        bucket = boxes.setdefault(b, [0] * 5)
        ways = int(row['ways'])
        best = int(row['best'])
        bucket[0] += ways * best
        selected = []
        for i, extra in enumerate(levels, 1):
            selected.extend(extra)
            fresh = min(int(row['intersection']),
                        sum(size * bound(hist, k + d, selected)[0] for d, size in enumerate(excess)))
            check(fresh <= best, 'regression')
            best = fresh
            bucket[i] += ways * fresh
    totals = [sum(col) for col in zip(*boxes.values(), strict=True)]
    check(len(boxes) == 157 and totals[0] == baseline, 'changed panel')
    return (mode, *totals, ratio(totals[-1], baseline),
            sum(v[-1] < v[0] for v in boxes.values()), ratio(boxes[125][-1], totals[-1]))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    print('small binary panels', tiny())
    results = []
    for mode in ('reroot', 'palette'):
        results.append(pilot(mode, args.run, args.data))
        print(results[-1])
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / 'd6-capacity-pilot.tsv',
          'mode native binary2 binary3 binary4 full fraction improved_boxes share_125', results)
