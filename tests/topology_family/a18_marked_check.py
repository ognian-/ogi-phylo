"""Audit the A18 capacity arithmetic independently of the binary volume audit.

python3 -B tests/topology_family/a18_marked_check.py MODE RUN OUTPUT [--data DATA]
"""
from argparse import ArgumentParser
from itertools import accumulate
from math import comb
from pathlib import Path

from a17_marked import ROOT, bound, check, ratio, read, table
from a18_marked import pins


def weighted(hist, k, events, incumbent):
    """Integer price dual, every order and prefix of restricted events."""
    floor = max(0, k)
    best = (incumbent, 0, 0)
    for r in (1, 2):
        budgets = accumulate(sorted(t[2+r] for t in events if len(t) == 5))
        weights = [(comb(w, r), w, hist[w]) for w in range(floor, len(hist)) if hist[w]]
        for h, budget in enumerate(budgets, 1):
            # For positive p, p*N <= budget + sum(max(0,p-price)).
            # Scan the breakpoints, keeping the total count and cost
            # strictly below each new price. Ties give the same result.
            offers = sorted((max(0, k+h-w) * scale, mass) for scale, w, mass in weights)
            quantity = expense = 0
            for price, mass in offers:
                if price:
                    best = min(best, (quantity + (budget-expense)//price, r, h))
                quantity += mass
                expense += mass * price
    return best


def classify(a15, detail, bounds, row):
    hist = list(map(int, detail['histogram'].split(',')))
    buckets = list(map(int, detail['excess'].split(',')))
    events = [tuple(map(int, item.split('/'))) for item in detail['mixed_events'].split(',') if item]
    check(len(set(t[:2] for t in events)) == len(events), 'duplicate event')
    k = int(a15['base']) + int(a15['questions']) - 853
    series = []
    price = [0] * 4
    for d, mass in enumerate(buckets):
        floor = k + d
        amounts = []
        prior = int(detail['projected_counts'].split(',')[d])
        for r in range(3):
            limits = [min(v // comb(floor, j) if j else v
                          for j, v in enumerate(t[2:]) if j == 0 or j <= min(r, floor))
                      for t in events]
            value, prefix = bound(hist, floor, limits)
            check(value <= prior, 'weaker marginal')
            prior = value
            amounts.append(value)
        best = weighted(hist, floor, events, value)
        series.append((value, prefix, *best))
        for j, q in enumerate([*amounts, best[0]]):
            price[j] += q * mass

    headers = ('mixed_counts', 'mixed_prefix', 'allocation_counts',
               'allocation_order', 'allocation_prefix')
    for key, values in zip(headers, zip(*series, strict=True), strict=True):
        check(detail[key] == ','.join(map(str, values)),
              (detail['box'], detail['class'], key, values, detail[key]))
    names = ('binary_upper', 'first_upper', 'mixed_upper', 'upper')
    check(price == [int(detail[x]) for x in names], 'wrong weighted total')
    check(int(row['exact']) == price[-1], 'wrong class result')
    for key in ('ways', 'intersection', 'box', 'class'):
        check(row[key] == bounds[key], 'changed previous result')
    final = [min(int(row['intersection']), x) for x in [int(detail['a17_upper']), *price]]
    check(final[0] == int(bounds['best']) and final[-1] == int(row['best']), 'wrong minimum')
    return [int(row['ways']) * v for v in final], len(events), sum(len(t) == 5 for t in events)


def summarize(mode, native, data, output):
    prior, previous, current = pins(data, mode, native)
    boxes = {}
    seen = set()
    rows = questions = queried = 0
    for old, detail, meta, before, row in zip(
            read(prior, 'exact-marks.tsv'), read(native, 'exact-marks.tsv'), read(prior, 'distinguish.tsv'),
            read(prior, 'exact-bounds.tsv'), read(native, 'exact-bounds.tsv'), strict=True):
        for key in old:
            check(detail[key if key != 'upper' else 'a17_upper'] == old[key], 'changed ' + key)
        b, c = int(row['box']), int(row['class'])
        check((b, c) not in seen and (b, c) == (int(detail['box']), int(detail['class'])),
              'changed or duplicate receipt')
        seen.add((b, c))
        values, n, q = classify(meta, detail, before, row)
        rows += values[-1] < values[0]
        questions += n
        queried += q
        totals = boxes.setdefault(b, [0] * 5)
        for j, v in enumerate(values):
            totals[j] += v
    totals = [sum(t) for t in zip(*boxes.values(), strict=True)]
    check(len(seen) == 552 and len(boxes) == 157 and totals[0] == previous and totals[-1] == current,
          'wrong grand total')
    pilot = next(x for x in read(ROOT / 'publication/A17-B17', 'd6-capacity-joint.tsv') if x['mode'] == mode)
    original = int(pilot['pilot_other'])
    output.mkdir(parents=True, exist_ok=True)
    table(output / f'd6-mixed-{mode}.tsv',
          'mode a17 pilot binary first second weighted fraction_a17 fraction_pilot strict_rows '
          'strict_boxes events restricted',
          [(mode, previous, original, *totals[1:], ratio(current, previous), ratio(current, original),
            rows, sum(v[-1] < v[0] for v in boxes.values()), questions, queried)])
    table(output / f'd6-mixed-boxes-{mode}.tsv', 'box a17 binary first second weighted share',
          [(b, *v, ratio(v[-1], current)) for b, v in sorted(boxes.items())])
    print(mode, 'verified', len(seen), 'rows with', questions, 'events and', queried, 'mixed moments')
    print('Totals', totals)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['reroot', 'palette'])
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    summarize(args.mode, args.run, args.data, args.output)
