"""Audit d6 A16 exact mark counts against the pinned A15/A14 premises.

Run python3 -B tests/topology_family/a16_marked.py MODE RUN OUTPUT [--data DATA]
for MODE=reroot or palette with RUN the corresponding A16 result directory.
Each unrestricted marked skeleton tree counts once, including multiple
explanations of the same column. The recovered distribution supplies a
necessary-condition bound on legal optima, preserving existing A15 bounds.
"""
from argparse import ArgumentParser
import csv
import hashlib
import json
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from math import comb, prod
from pathlib import Path
from random import Random

from a6_report import ratio
from a15_marked import (BASES, Fitch, baseline, bits, check, contract,
                        explanations, floor, inputs, profiles)
from a15_marked_oracle import f, sides, trees

from campaign import table

ROOT = Path(__file__).resolve().parents[2]


def exact(n, weights):
    """Coefficients of sum_T (1+z)^W(T) at a single junction with n ports.

    Each marked split has one smaller side X (fixed choice on ties).
    Compatible chosen sides are disjoint or nested. Inside X, the maximal
    selected proper subsides must be disjoint. Partition on a pivot child,
    removing its intersecting neighbors only when selected. The selected
    child loses |X|-1 parent slots and contributes its own forest polynomial.
    Remaining slots can be resolved freely. Extra unselected marks in a
    completion are allowed, as required for binomial moments.
    """
    full = (1 << n) - 1
    ids = sorted(weights, key=lambda x: (x.bit_count(), x))
    check(n >= 3 and all(0 < x < full and 2 <= x.bit_count() <= n // 2 and
                         (x ^ full) not in weights and weights[x] > 0 for x in ids),
          'invalid split orientation or multiplicity')
    check(len(ids) <= 400 and sum(weights.values()) <= 1024, 'Python control size cap')
    conflict = [sum(1 << j for j, y in enumerate(ids) if x & y) for x in ids]
    bank = {}

    @cache
    def disjoint(active):
        if not active:
            return {(0, 0): 1}
        check(disjoint.cache_info().currsize < 250000, 'Python control state cap')
        choices = (m.bit_length() - 1 for m in bits(active))
        k = max(choices, key=lambda j: (conflict[j] & active).bit_count())
        x = ids[k]
        totals = Counter(disjoint(active ^ (1 << k)))
        loss = x.bit_count() - 1
        for (p, r), v in disjoint(active & ~conflict[k]).items():
            for s, w in bank[x].items():
                totals[p + loss, r + s] += v * w
        return totals

    for x in ids + [full]:
        # At the unrooted top there is one fewer slot for the parent.
        slots = n - 1 if x == full else x.bit_count()
        active = sum(1 << j for j, y in enumerate(ids) if y & x == y and y != x)
        poly = Counter()
        for (loss, r), v in disjoint(active).items():
            check(loss <= slots - 2, 'overfull forest')
            p = v * f(slots - loss)
            if x == full:
                poly[r] += p
            else:
                for s in range(1, weights[x] + 1):
                    poly[r + s] += p * comb(weights[x], s)
        bank[x] = poly
    check(bank[full][0] == f(n - 1), 'unmarked mass')
    check(bank[full][1] == sum(w * f(x.bit_count()) * f(n - x.bit_count())
                              for x, w in weights.items()), 'first moment')
    size = disjoint.cache_info().currsize
    disjoint.cache_clear()
    return bank[full], size


def invert(moments):
    """Positive histogram by descending triangular binomial inversion."""
    d = max(moments)
    hist = [0] * (d + 1)
    for k in range(d, -1, -1):
        hist[k] = moments[k] - sum(comb(j, k) * hist[j] for j in range(k + 1, d + 1))
        check(hist[k] >= 0, 'negative mark frequency')
    check(sum(hist) == moments[0], 'bad reconstructed mass')
    return hist


def tiny():
    """All labelled trees on 3–8 terminals, testing both tie orientations."""
    rng = Random(32125)
    shapes = panels = 0
    for n in range(3, 9):
        full = (1 << n) - 1
        catalog = trees((1 << (n - 1)) - 1)
        check(len(catalog) == f(n - 1), 'missing literal trees')
        shapes += len(catalog)
        for flip in (False, True):
            def orient(x):
                a, b = x.bit_count(), (x ^ full).bit_count()
                return x ^ full if a > b or (a == b and flip) else x

            displayed = [tuple(orient(x) for x in sides(tree)[1][:-1]) for tree in catalog]
            universe = sorted({x for t in displayed for x in t})
            # Small representative panels keep the graph of intersecting
            # edges tractable. Literal enumeration above covers every tree.
            cases = [{}, {x: 2 for x in universe if x.bit_count() == 2}]
            for _ in range(5):
                cases.append({x: rng.randrange(1, 7) for x in rng.choice(displayed)})
                cases.append({x: rng.randrange(1, 7) for x in
                              rng.sample(universe, min(18, len(universe)))})
            for w in cases:
                truth = Counter(sum(w.get(x, 0) for x in tree) for tree in displayed)
                moments, _ = exact(n, w)
                hist = invert(moments)
                check(len(hist) == max(truth) + 1 and
                      all(v == truth[j] for j, v in enumerate(hist)), 'tiny histogram')
                panels += 1
    return dict(trees=shapes, weighted_panels=panels)


@cache
def junction(n, weights):
    return exact(n, dict(weights))


def price_buckets(folder):
    """Regional counts from named roots. Work with full integer excesses
    until reducing to the native last bucket when the product is complete.
    """
    retained = defaultdict(Counter)
    for row in read(folder, 'regional.tsv'):
        if row['status'] == 'keep':
            retained[row['entry']][int(row['score'])] += int(row['trees'])
    calls = iter(read(folder, 'regional-inputs.tsv'))
    result = {}
    for box in read(folder, 'regions.tsv'):
        dist = Counter({0: 1})
        for limit in box['kept'].split(','):
            prices = retained[next(calls)['entry']]
            check(sum(prices.values()) == int(limit), 'regional price disagreement')
            new = Counter()
            least = min(prices)
            for i, j in product(dist, prices):
                new[i + j - least] += dist[i] * prices[j]
            dist = new
        values = [0] * (1 + min(64, max(dist)))
        for d, w in dist.items():
            values[min(64, d)] += w
        result[int(box['box'])] = values
    check(next(calls, None) is None, 'leftover regional price calls')
    return result


def evaluate(ports, parts, bans, price, exterior, unpack, old, ceiling, excess):
    costs, states, counts = zip(*ports)
    base = sum(costs) + price
    interiors = prod(counts)
    total = prod(f(len(ch)) for ch in parts.values())
    largest = max(parts.values(), key=len)
    reps = [(child & -child).bit_length() - 1 for child in largest] + [-1]
    asked = blocked = omitted = 0
    events, rare = Counter(), []
    for site, masks in enumerate(zip(*map(unpack, states), exterior, strict=True), 1):
        floor_cost = floor(frozenset(masks))
        base += floor_cost
        if floor_cost != 1:
            continue
        edges, skipped = explanations(masks, parts, bans)
        omitted += skipped
        if edges is None:
            continue
        asked += 1
        blocked += int(not edges)
        events.update(edges)
        freq = Counter(masks[i] for i in reps)
        a, b = sorted((freq[x] for x in BASES), reverse=True)[:2]
        if b >= 5:
            lifts, rem = divmod(total, f(a + b - 1))
            check(not rem, 'nonintegral extension count')
            rare.append((lifts * f(a) * f(b) * (2 * (a + b) - 5), site))
    rare.sort()
    fields = dict(ports=len(ports), vertices=len(parts), base=base, questions=asked,
                  blocked=blocked, omitted=omitted, edges=len(events), rare=len(rare),
                  interiors=interiors, skeletons=total, sites=','.join(str(s) for _, s in rare))
    for k, v in fields.items():
        check(old[k] == str(v), f'changed A15 field {k}')
    moments = Counter({0: 1})
    for vertex, children in parts.items():
        weights = tuple(sorted((s, m) for (v, s), m in events.items() if vertex == v))
        factor, _ = junction(len(children) + 1, weights)
        z = Counter()
        for i, j in product(moments, factor):
            z[i + j] += moments[i] * factor[j]
        moments = z
    relaxed = {j: int(old[f'm{j}']) for j in range(10)}
    check(total == moments[0] == relaxed[0] and moments[1] == relaxed[1], 'A15 mismatch')
    check(all(0 <= moments[j] <= relaxed[j] for j in relaxed), 'relaxation undercount')
    hist = invert(moments)
    best = [(total, 0)] * 3
    exceptions = 0
    limits = [total] * len(excess)
    for h in range(len(rare) + 1):
        if h:
            exceptions += rare[h-1][0]
        threshold = max(0, base + asked + h - ceiling)
        for i, coefficients in enumerate((relaxed, moments)):
            for j in range(1, min(threshold, 9) + 1):
                best[i] = min(best[i], (exceptions + coefficients[j] // comb(threshold, j), h))
        best[2] = min(best[2], (exceptions + sum(hist[threshold:]), h))
        for d in range(len(excess)):
            start = max(0, base + asked + h + d - ceiling)
            limits[d] = min(limits[d], exceptions + sum(hist[start:]))
    check(limits[0] == best[2][0] and sum(excess) == interiors, 'bad price bucket')
    costed = sum(u * w for u, w in zip(limits, excess, strict=True))
    check(costed <= interiors * best[2][0], 'price bucket regression')
    check(best[0][0] * interiors == int(old['upper']), 'A15 union bound')
    check(best[2][0] <= best[1][0] <= best[0][0], 'inconsistent bound order')
    return dict(prefix9=best[1][1], prefix=best[2][1], degree9_upper=best[1][0] * interiors,
                tail_upper=best[2][0] * interiors, upper=costed, degree=len(hist) - 1,
                excess=','.join(map(str, excess)), excess_bounds=','.join(map(str, limits)),
                moments=','.join(str(moments[k]) for k in range(len(hist))),
                histogram=','.join(map(str, hist)))


def read(folder, file):
    with (folder / file).open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def audit(data, mode, new, output):
    print('Independent exhaustive controls', tiny())
    run = data / 'larch3-A15-B15.PsYgo0iE'
    out = run / 'replay' / mode
    pins = dict(line.split()[::-1] for line in
                (ROOT / 'publication/benchmark-a15-b15.sha256').read_text().splitlines())
    for name in ('regions.json', 'distinguish.tsv', 'refined.tsv', 'uppers.tsv'):
        with (out / name).open('rb') as stream:
            check(hashlib.file_digest(stream, 'sha256').hexdigest() == pins[f'replay/{mode}/{name}'],
                  'unrecognized A15 input')
    report, folder = baseline(data / 'larch3-A14-B14.nva7PCJK/replay', out)
    check(report['score'] == 853 and report['method'] == 'intersection', 'wrong run')
    n, cols, boxes, _, cut = inputs(data / 'larch3-r21.e5SIe8JE',
                                    data / 'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(cols)
    groups = profiles(folder, fitch)
    classes = {}
    for row in read(folder, 'pool.tsv'):
        k = int(row['class'])
        if k:
            masks = tuple(int(z, 16) or c[0] for z, c in zip(row['joint_masks'], cols, strict=True))
            price = int(row['price']), masks
            check(classes.setdefault(k, price) == price, 'price disagreement')

    @cache
    def unpack(state):
        return tuple(int(z, 16) for z in format(state, f'0{len(cols)}x'))

    # Reconstruct the expected receipt from pinned premises alone before
    # looking at any of the A16 output.
    expected = {}
    excess = price_buckets(folder)
    for old in read(out, 'distinguish.tsv'):
        b, k = int(old['box']), int(old['class'])
        expected[b, k] = evaluate(*contract(boxes[b], n, cut, groups[b], fitch), *classes[k],
                                  unpack, old, report['score'], excess[b])
    print('Reconstructed', len(expected), 'rows from A15 inputs')
    previous, agg = read(out, 'uppers.tsv'), read(new, 'uppers.tsv')
    check(agg[:-1] == previous and agg[-1]['method'] == 'exact_marks', 'changed A15 stages')
    for file in ('distinguish.tsv', 'refined.tsv'):
        check((new / file).read_bytes() == (out / file).read_bytes(), 'changed ' + file)
    current = json.loads((new / 'regions.json').read_text())
    check(current['method'] == 'exact_marks', 'wrong A16 run')
    for name in ('score', 'source_sha256', 'premise_sha256', 'scope', 'reroot', 'candidates'):
        check(current[name] == report[name], 'changed ' + name)
    totals = [0, 0, 0, 0]
    by_box = {}
    seen = set()
    changed = hits = junctions = max_scopes = max_cells = 0
    degrees = []
    for old, row, detail, receipt in zip(read(out, 'distinguish.tsv'), read(out, 'refined.tsv'),
                                         read(new, 'exact-marks.tsv'), read(new, 'exact-bounds.tsv'),
                                         strict=True):
        b, k = int(row['box']), int(row['class'])
        check((b, k) not in seen and all(row[name] == r[name] for r in (old, detail, receipt)
                                        for name in ('box', 'class')), 'mismatched panel rows')
        seen.add((b, k))
        ways, a15 = int(row['ways']), int(row['intersection'])
        check(a15 == min(int(row['forest']), int(old['upper'])) and ways > 0, 'bad prior bound')
        check(detail['status'] == 'exact', 'unexpected fallback')
        derived = expected[b, k]
        for field, value in derived.items():
            check(str(value) == detail[field], f'box {b} class {k} bad {field}')
        values = [a15] + [min(a15, derived[x]) for x in ('degree9_upper', 'tail_upper', 'upper')]
        check([int(receipt[key]) for key in ('ways', 'intersection', 'exact', 'best')] ==
              [ways, a15, derived['upper'], values[-1]], f'bad composition in box {b}, class {k}')
        changed += values[-1] < a15
        hits += int(detail['hits'])
        junctions += int(old['vertices'])
        max_scopes = max(max_scopes, int(detail['scopes']))
        max_cells = max(max_cells, int(detail['cells']))
        degrees.append(derived['degree'])
        per = by_box.setdefault(b, [0, 0, 0, 0])
        for i, v in enumerate(values):
            per[i] += v * ways
            totals[i] += v * ways
    check(len(seen) == 552 and len(by_box) == 157 and totals[0] == int(report['upper']),
          'incorrect full replay')
    check(totals[-1] == int(agg[-1]['upper']) == int(current['upper']), 'wrong final upper')
    improved = sum(1 for v in by_box.values() if v[-1] < v[0])
    output.mkdir(parents=True, exist_ok=True)
    table(output / f'd6-marks-{mode}.tsv',
          'box a15 degree9 exact_tail costed fraction_of_a15 share',
          [(b, *v, ratio(v[-1], v[0]), ratio(v[-1], totals[-1])) for b, v in sorted(by_box.items())])
    table(output / f'd6-mark-summary-{mode}.tsv',
          'mode a15 degree9 exact_tail costed fraction_of_a15 fraction_of_a12 rows_improved boxes_improved '
          'degree_low degree_high scopes_high cells_high reused junctions',
          [(mode, *totals, ratio(totals[-1], totals[0]), ratio(totals[-1], int(report['candidates'])),
            changed, improved, min(degrees), max(degrees), max_scopes, max_cells, hits, junctions)])
    print(mode, 'verified all', len(seen), 'complete histograms on', len(by_box), 'boxes')
    print('A15, compatible degree nine, full tail, cost strata', totals)


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['reroot', 'palette'])
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    audit(args.data, args.mode, args.run, args.output)
