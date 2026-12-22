"""Offline d6 exception-capacity pilot after verifying both A16 filters.

python3 -B tests/topology_family/a16_marked_pilot.py RUN OUTPUT [--data DATA]
RUN contains verified reroot/ and palette/ arms. The prior check by
a16_marked.py is a premise. No native command uses this refinement.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from itertools import product
from pathlib import Path
from random import Random

from a15_marked import BASES, Fitch, check, contract, f, inputs, profiles
from a16_marked import ROOT, ratio, read, table


def ceiling(hist, k, volumes):
    """For each prefix spend its total volume on the smallest deficits."""
    floor = max(k, 0)
    best = sum(hist[floor:])
    union = best
    capacity = 0
    for i, size in enumerate(sorted(volumes), 1):
        need = k + i
        capacity += size
        free = sum(hist[max(0, need):])
        union = min(union, free + capacity)
        available = capacity
        count = free
        for w in range(min(len(hist), need) - 1, floor - 1, -1):
            required = need - w
            take = min(hist[w], available // required)
            count += take
            available -= take * required
            if take < hist[w]:
                break
        best = min(best, count)
    check(0 <= best <= union, 'exception capacity regression')
    return best, union


def small():
    """Enumerate possible memberships of four objects in three events."""
    rng = Random(1601)
    strict = 0
    for _ in range(128):
        scores = [rng.randrange(6) for _ in range(4)]
        k = rng.randrange(-2, 5)
        limits = [rng.randrange(5) for _ in range(3)]
        hist = [scores.count(i) for i in range(6)]
        choices = [[m for m in range(16) if m.bit_count() <= x] for x in limits]
        truth = max(sum(s + sum((m >> j) & 1 for m in hits) >= k + 3
                        for j, s in enumerate(scores)) for hits in product(*choices))
        bound, old = ceiling(hist, k, limits)
        check(truth <= bound <= old, 'bad small capacity bound')
        strict += old > bound
    check(strict > 0, 'missing strict control')
    return strict


def analyze(mode, data, root):
    n, cols, boxes, _, cut = inputs(data / 'larch3-r21.e5SIe8JE',
                                    data / 'larch3-A13-B13.Qmik1IPg/run/all')
    native = root / mode
    fitch = Fitch(cols)
    regions = profiles(native, fitch)
    prices = {}
    for row in read(native, 'pool.tsv'):
        cls = int(row['class'])
        if cls:
            prices[cls] = tuple(int(z, 16) or c[0] for z, c in zip(row['joint_masks'], cols, strict=True))

    @cache
    def unpack(state):
        return tuple(int(z, 16) for z in format(state, f'0{len(cols)}x'))

    @cache
    def panels(b):
        ports, parts, _ = contract(boxes[b], n, cut, regions[b], fitch)
        largest = max(parts.values(), key=len)
        reps = [(c & -c).bit_length() - 1 for c in largest]
        return [unpack(ports[i][1]) for i in reps]

    prior, fresh = Counter(), Counter()
    seen = set()
    for row, mark, a15 in zip(read(native, 'exact-bounds.tsv'), read(native, 'exact-marks.tsv'),
                              read(native, 'distinguish.tsv'), strict=True):
        b, c = int(row['box']), int(row['class'])
        check((b, c) not in seen and mark['status'] == 'exact' and
              all(row[k] == mark[k] == a15[k] for k in ('box', 'class')), 'changed panel')
        seen.add((b, c))
        hist = list(map(int, mark['histogram'].split(',')))
        excess = list(map(int, mark['excess'].split(',')))
        representatives = panels(b) + [prices[c]]
        volumes = []
        for field in filter(None, a15['sites'].split(',')):
            freq = Counter(v[int(field) - 1] for v in representatives)
            x, y = sorted((freq[j] for j in BASES), reverse=True)[:2]
            lifts, rem = divmod(sum(hist), f(x + y - 1))
            check(y >= 5 and not rem, 'incorrect two-change exception')
            volumes.append(lifts * f(x) * f(y) * (2 * (x + y) - 5))
        k = int(a15['base']) + int(a15['questions']) - 853
        old, new = 0, 0
        limits = list(map(int, mark['excess_bounds'].split(',')))
        for d, (mass, expected) in enumerate(zip(excess, limits, strict=True)):
            candidate, baseline = ceiling(hist, k + d, volumes)
            check(baseline == expected, 'different native exception volume')
            old += mass * baseline
            new += mass * candidate
        check(old == int(row['exact']) == int(mark['upper']), 'different native upper')
        ways = int(row['ways'])
        prior[b] += ways * int(row['best'])
        fresh[b] += ways * min(int(row['best']), new)
    totals = read(native, 'uppers.tsv')[-1]
    check(totals['method'] == 'exact_marks' and sum(prior.values()) == int(totals['upper']) and
          len(seen) == 552 and len(prior) == 157, 'wrong A16 run')
    total, previous = sum(fresh.values()), sum(prior.values())
    return (mode, previous, total, ratio(total, previous), sum(fresh[b] < x for b, x in prior.items()),
            ratio(fresh[125], total))


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    print('strict small controls', small())
    results = [analyze(mode, args.data, args.run) for mode in ('reroot', 'palette')]
    args.output.mkdir(parents=True, exist_ok=True)
    table(args.output / 'd6-mark-pilot.tsv', 'mode native pilot fraction improved_boxes share_125', results)
    print(results)
