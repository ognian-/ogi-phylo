"""Audit every d6 exception volume and capacity decision on the A16 premises.

python3 -B tests/topology_family/a17_marked.py MODE RUN OUTPUT [--data DATA]
RUN holds one native A17 result. MODE is reroot or palette. Use a16_marked.py
on the pinned A16 run for the underlying unrestricted mark histogram.
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache
from hashlib import file_digest
from itertools import product
import json
from pathlib import Path

from a15_marked import BASES, Fitch, bits, check, contract, explanations, f, floor, inputs, profiles
from a16_marked import ROOT, ratio, read, table
from a16_marked_pilot import ceiling


def bound(hist, k, volumes):
    """Integer dual of the prefix budget. For any positive price r,
    r times the survivor count is at most capacity plus the sum of
    (r - deficit)_+ over eligible objects. Try every breakpoint.
    """
    suffix = [0] * (len(hist) + 1)
    for i in reversed(range(len(hist))):
        suffix[i] = suffix[i + 1] + hist[i]
    best = suffix[min(len(hist), max(0, k))]
    prefix = budget = 0
    for h, amount in enumerate(sorted(volumes), 1):
        budget += amount
        if budget >= h * best:
            break
        value = budget
        for r in range(1, h + 1):
            # For 1 <= r <= h only objects eligible at k contribute.
            start = min(len(hist), max(0, k + h - r + 1))
            value += suffix[start]
            candidate = value // r
            if candidate < best:
                best = candidate
                prefix = h
    return best, prefix


def tiny():
    """Exhaustive incidence controls for three labelled objects/events."""
    trials, improved = 0, 0
    for scores in product(range(4), repeat=3):
        if tuple(sorted(scores)) != scores:
            continue
        hist = [scores.count(i) for i in range(4)]
        for k in range(-3, 5):
            best = Counter()
            for masks in product(range(8), repeat=3):
                sizes = tuple(sorted(x.bit_count() for x in masks))
                live = sum(s + sum((m >> j) & 1 for m in masks) >= k + 3
                           for j, s in enumerate(scores))
                best[sizes] = max(best[sizes], live)
            for sizes, true in best.items():
                answer, _ = bound(hist, k, sizes)
                pilot, union = ceiling(hist, k, sizes)
                check(true == answer == pilot and answer <= union, 'wrong small capacity')
                trials += 1
                improved += answer < union
    check(improved > 0, 'missing strict control')
    return trials, improved


def pin(data, mode, native):
    prior = data / 'larch3-A16-B16.MlbTX4vQ/replay' / mode
    pins = dict(line.split()[::-1] for line in
                (ROOT / 'publication/benchmark-a16-b16.sha256').read_text().splitlines())
    same = ('regional.tsv', 'regional-inputs.tsv', 'regional-rules.tsv', 'pool.tsv',
            'regions.tsv', 'distinguish.tsv', 'refined.tsv')
    for name in (*same, 'regions.json', 'exact-bounds.tsv', 'exact-marks.tsv', 'uppers.tsv'):
        with (prior / name).open('rb') as stream:
            digest = file_digest(stream, 'sha256').hexdigest()
        check(digest == pins[f'replay/{mode}/{name}'], 'bad A16 premise ' + name)
        if name in same:
            with (native / name).open('rb') as stream:
                check(file_digest(stream, 'sha256').hexdigest() == digest, 'changed ' + name)
    control = json.loads((prior / 'regions.json').read_text())
    result = json.loads((native / 'regions.json').read_text())
    for name in ('score', 'source_sha256', 'premise_sha256', 'scope', 'reroot', 'candidates', 'method'):
        check(control[name] == result[name], 'changed ' + name)
    old, new = read(prior, 'uppers.tsv'), read(native, 'uppers.tsv')
    check(control['score'] == 853 and old[:-1] == new[:-1] and new[-1]['method'] == 'exact_marks',
          'changed ledger')
    check(old[-1]['upper'] == control['upper'] and new[-1]['upper'] == result['upper'],
          'wrong totals')
    return prior, int(control['upper']), int(result['upper'])


def cases(data, prior, *, with_bans=False):
    n, cols, boxes, _, cut = inputs(data / 'larch3-r21.e5SIe8JE',
                                    data / 'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    regions = profiles(prior, fitch)
    prices = {}
    for row in read(prior, 'pool.tsv'):
        cls = int(row['class'])
        if cls:
            prices[cls] = tuple(int(z, 16) or c[0] for z, c in zip(row['joint_masks'], cols, strict=True))

    @cache
    def unpack(state):
        return tuple(int(z, 16) for z in format(state, f'0{len(cols)}x'))

    @cache
    def skeleton(box):
        ports, parts, bans = contract(boxes[box], n, cut, regions[box], fitch)
        return [unpack(v[1]) for v in ports], parts, bans

    for a15, marks, bounds in zip(*(read(prior, name + '.tsv') for name in
                                  ('distinguish', 'exact-marks', 'exact-bounds')), strict=True):
        box, cls = int(marks['box']), int(marks['class'])
        ports, parts, bans = skeleton(box)
        check(marks['status'] == 'exact', 'incomplete A16 polynomial')
        columns = {}
        for site, states in enumerate(zip(*ports, prices[cls], strict=True), 1):
            if floor(frozenset(states)) == 1 and explanations(states, parts, bans)[0] is not None:
                columns[site] = states
        check(len(columns) == int(a15['questions']), 'missing site')
        row = box, cls, a15, marks, bounds, parts, columns
        yield row + (bans,) if with_bans else row


def original(a15, parts, columns, total):
    indices = [(c & -c).bit_length() - 1 for c in max(parts.values(), key=len)] + [-1]
    result = {}
    for site, states in columns.items():
        freq = Counter(states[t] for t in indices)
        a, b = sorted((freq[c] for c in BASES), reverse=True)[:2]
        if b >= 5:
            lifts, rem = divmod(total, f(a + b - 1))
            check(not rem, 'nonintegral A16 extension')
            result[site] = lifts * f(a) * f(b) * (2 * (a + b) - 5)
    check(list(sorted(result, key=result.get)) == list(map(int, filter(None, a15['sites'].split(',')))),
          'changed A16 exception order')
    return result


def estimates(parts, states, total):
    """Enumerate all representative choices, ignoring repeated colors.
    Multiply independent one-change counts on directly attached terminals.
    """
    full = (1 << len(states)) - 1
    best, forced = total, []
    for node, children in parts.items():
        edges = [*children, full ^ node]
        leaf = [states[x.bit_length() - 1] for x in edges if x.bit_count() == 1]
        colors = [frozenset(states[y.bit_length() - 1] for y in bits(x)) & set(BASES) for x in edges]
        for choice in product(*(s for s in colors if s)):
            freq = Counter(choice)
            check(len(freq) <= 2, 'three forced colors')
            if len(freq) < 2:
                continue
            a, b = sorted(freq.values(), reverse=True)
            if b >= 3:
                lifts, rem = divmod(total, f(a + b - 1))
                check(not rem, 'nonintegral projection')
                best = min(best, lifts * f(a) * f(b) * (2 * (a + b) - 5))
        concrete = sorted(set(leaf) & set(BASES))
        if len(concrete) == 2:
            forced.append(tuple(leaf.count(c) for c in concrete))
    if len(forced) >= 3:
        best = 0
    if len(forced) == 2:
        direct = total
        for a, b in forced:
            lifts, rem = divmod(direct, f(a + b - 1))
            check(not rem, 'nonintegral direct-terminal restriction')
            direct = lifts * f(a) * f(b)
        best = min(best, direct)
    return best


def analyze(mode, native, data, output):
    prior, previous, current = pin(data, mode, native)
    stats, by_box = Counter(), {}
    seen = set()
    for case, detail, row in zip(cases(data, prior), read(native, 'exact-marks.tsv'),
                                 read(native, 'exact-bounds.tsv'), strict=True):
        b, c, a15, marks, bounds, parts, columns = case
        check((b, c) not in seen, 'duplicate receipt')
        seen.add((b, c))
        for key in marks:
            check(detail[key if key != 'upper' else 'a16_upper'] == marks[key],
                  f'changed A16 {key} at {b} {c}')
        for key in ('box', 'class', 'ways', 'intersection'):
            check(row[key] == bounds[key], 'changed prior class')
        hist = list(map(int, marks['histogram'].split(',')))
        excess = list(map(int, marks['excess'].split(',')))
        total = sum(hist)
        old = original(a15, parts, columns, total)
        all_sites = {s: estimates(parts, masks, total) for s, masks in columns.items()}
        active = sorted((v, s) for s, v in all_sites.items() if v < total)
        check(detail['projections'] == ','.join(f'{s}={v}' for v, s in active), 'projection mismatch')
        check(all(all_sites[s] <= v for s, v in old.items()), 'weaker projection')
        threshold = int(a15['base']) + int(a15['questions']) - 853
        weighted = [int(bounds['exact'])]
        for tag, volumes in (('capacity', list(old.values())), ('projected', [v for v, _ in active])):
            results = [bound(hist, threshold + d, volumes) for d in range(len(excess))]
            counts, prefix = zip(*results)
            for key, values in (('counts', counts), ('prefix', prefix)):
                check(detail[tag + '_' + key] == ','.join(map(str, values)),
                      f'wrong {tag} {key} on {b} {c}')
            amount = sum(x * y for x, y in zip(excess, counts, strict=True))
            check(amount <= weighted[-1], 'regression')
            weighted.append(amount)
        check(weighted[1:] == [int(detail['capacity_upper']), int(detail['upper'])],
              'wrong weighted counts')
        values = [min(x, int(row['intersection'])) for x in weighted]
        check(values[0] == int(bounds['best']) and values[-1] == int(row['best']) and
              int(row['exact']) == weighted[-1], 'bad ledger composition')
        per = by_box.setdefault(b, [0, 0, 0])
        for j, v in enumerate(values):
            per[j] += int(row['ways']) * v
        stats['strict'] += values[-1] < values[0]
        stats['capacity'] += values[1] < values[0]
        stats['projected'] += values[-1] < values[1]
    totals = [sum(v) for v in zip(*by_box.values(), strict=True)]
    check(len(seen) == 552 and len(by_box) == 157 and totals[0] == previous and totals[2] == current,
          'panel mismatch')
    pilot = next(r for r in read(ROOT / 'publication/A16-B16', 'd6-mark-pilot.tsv') if r['mode'] == mode)
    check(totals[1] == int(pilot['pilot']), 'changed capacity pilot result')
    output.mkdir(parents=True, exist_ok=True)
    table(output / f'd6-capacity-{mode}.tsv',
          'mode a16 capacity projected fraction_a16 fraction_capacity strict_rows capacity_rows '
          'projected_rows strict_boxes capacity_boxes projected_boxes',
          [(mode, *totals, ratio(current, previous), ratio(current, totals[1]), stats['strict'],
            stats['capacity'], stats['projected'],
            *(sum(v[i] < v[j] for v in by_box.values()) for i, j in ((2, 0), (1, 0), (2, 1))))])
    table(output / f'd6-capacity-boxes-{mode}.tsv', 'box a16 capacity projected fraction_a16 share',
          [(b, *v, ratio(v[-1], v[0]), ratio(v[-1], current)) for b, v in sorted(by_box.items())])
    print(mode, 'verified all', len(seen), 'rows across', len(by_box), 'boxes')
    print('A16, capacity, projected', totals)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['reroot', 'palette'])
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    print('exhaustive controls, strict', tiny())
    analyze(args.mode, args.run, args.data, args.output)
