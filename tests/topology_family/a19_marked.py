"""Reconstruct the cubic mixed moments and audit all d6 budget arithmetic."""
import json
from argparse import ArgumentParser
from hashlib import file_digest
from fractions import Fraction
from itertools import combinations, accumulate
from math import comb
from pathlib import Path
from a17_marked import ROOT, cases, check, ratio, read, table
from a18_marked import restrictions, hierarchy, curve, colors


def triples(parts, columns, bans):
    edges = [(s[0], k) for s, k, _ in restrictions(columns, parts, bans) if k]
    # Enumerate multiplicity partitions lexicographically, independently
    # of the ordering used by the native mark collector.
    for n in range(1, 4):
        for selection in combinations(edges, n):
            if any(x & y not in (0, x, y) for (x, _), (y, _) in combinations(selection, 2)):
                continue
            weights = [q for _, q in selection]
            if n == 1:
                mass = comb(weights[0], 3)
            elif n == 2:
                a, b = weights
                mass = comb(a, 2)*b + a*comb(b, 2)
            else:
                a, b, c = weights
                mass = a*b*c
            if mass:
                yield hierarchy(parts, [x for x, _ in selection]), mass


def cubic(parts, columns, bans, sites):
    stem = max(parts)+1
    binary = []
    for site in sites:
        red, blue = max(colors(columns[site]), key=lambda p: sum(v.bit_count() for v in p))
        binary.append((red, blue, 1 if red & stem else 2 if blue & stem else 3))
    check(all(len(colors(columns[site])) == 1 for site in sites), 'ambiguous quotient')
    values = [0]*len(sites)
    for plan, mass in triples(parts, columns, bans):
        for i, (red, blue, exterior) in enumerate(binary):
            key = tuple((inputs, (direct & red).bit_count(), (direct & blue).bit_count())
                        for direct, inputs in plan)
            values[i] += curve(key, exterior)[0]*mass
    return values


def dual(hist, k, costs, budget, incumbent, policy):
    best = incumbent, 0, 0
    for h, amount in enumerate(accumulate(sorted(budget)), 1):
        choices = sorted((max(0, k+h-w)*costs[w], v) for w, v in enumerate(hist) if w >= k and v)
        count = expense = 0
        for price, mass in choices:
            if price:
                best = min(best, (count + (amount-expense)//price, policy, h))
            count += mass
            expense += price*mass
    return best


def numbers(row, name):
    return [int(x) for x in row[name].split(',')]


def audit(detail, meta, masses, parts, columns, bans):
    rows = [tuple(map(int, x.split('/'))) for x in detail['winning_events'].split(',')]
    bridge = [tuple(map(int, x.split('/'))) for x in detail['mixed_events'].split(',')]
    choices = sorted((x for x in bridge if len(x)==5 and x[1]==2), key=lambda x:x[4])[:9]
    sites = [x[0] for x in choices]
    check([x[0] for x in rows] == sites, 'wrong shortlist')
    third = cubic(parts, columns, bans, sites)
    check(third == [x[3] for x in rows], 'wrong third moment')
    second = []
    gates = int(detail['gates'])
    check(gates == {1:1, 2:1, 9:4, 10:4}.get(int(detail['class']), 0), 'wrong gate')
    for (_, n, finished, _, raw, overlap, placed, rest, net), choice in zip(rows, choices, strict=True):
        check(0 <= finished <= n and min(raw, overlap, placed, rest) >= 0, 'negative volume')
        check(rest <= choice[4] and overlap+placed <= raw, 'invalid correction')
        check(net == (min(choice[4], raw-overlap-placed+rest) if gates else choice[4]), 'wrong gated moment')
        second.append(net)
    k = int(meta['base']) + int(meta['questions']) - 853
    hist = numbers(detail, 'histogram')
    series = []
    for d, best in enumerate(numbers(detail, 'allocation_counts')):
        trials = []
        for policy, (u, v) in enumerate(((1, 0), (0, 1), (1, 1), (4, 1), (16, 1)), 2):
            costs = [u*comb(w, 2)+v*comb(w, 3) for w in range(len(hist))]
            values = [u*a+v*b for a, b in zip(second, third, strict=True)]
            trials.append(dual(hist, k+d, costs, values, best, policy))
        series.append((trials[0][0], trials[1][0], *min(trials)))
    keys = ('conditional_counts', 'third_counts', 'winning_counts', 'winning_policy', 'winning_prefix')
    for key, values in zip(keys, zip(*series, strict=True), strict=True):
        check(numbers(detail, key) == list(values), 'wrong price allocation '+key)
    totals = [sum(w*x for w, x in zip(masses, counts, strict=True))
              for counts in list(zip(*series, strict=True))[:3]]
    check(totals[-1] == int(detail['upper']), 'wrong optimum count')
    return totals, sum(x[2] for x in rows), sum(x[5] for x in rows), sum(x[6] for x in rows)


def dominance(native, mode, output):
    # For every higher price bucket and eligible w, C(w,3)/C(w,j)
    # increases with w. The minimum w already certifies all comparisons.
    records = []
    for row, meta in zip(read(native, 'exact-marks.tsv'), read(native, 'distinguish.tsv'), strict=True):
        if row['winning_events'] == '-':
            continue
        k = int(meta['base']) + int(meta['questions']) - 853
        check(k >= 3, 'cubic weights vanish')
        events = [tuple(map(int, x.split('/'))) for x in row['winning_events'].split(',')]
        mixed = [tuple(map(int, x.split('/'))) for x in row['mixed_events'].split(',')]
        prior = {s:(low, linear) for s,t,low,linear,_ in (v for v in mixed if len(v)==5) if t==2}
        for j in range(3):
            values = []
            for t in events:
                lower = (*prior[t[0]], t[-1])[j]
                values.append((Fraction(comb(k,j)*t[3], comb(k,3)*lower), t[0]))
            factor, site = max(values)
            check(factor < 1, 'pure cubic fails to dominate')
            records.append((mode, row['box'], row['class'], k, j, site,
                            factor.numerator, factor.denominator, ratio(factor.numerator, factor.denominator)))
    check(len(records)==18, 'missing dominance test')
    table(output/f'd6-dominance-{mode}.tsv', 'mode box class minimum_marks degree worst_site numerator denominator ratio', records)


def run(data, native, mode, output):
    old = data/'larch3-A18-B18.gDtsiCTc/capacity'/mode
    pins = dict(z.split()[::-1] for z in (ROOT/'publication/benchmark-a18-b18.sha256').read_text().splitlines())
    for name in ('exact-marks.tsv', 'exact-bounds.tsv', 'regions.json', 'pool.tsv', 'regional.tsv',
                 'regional-inputs.tsv', 'regional-rules.tsv', 'regions.tsv', 'distinguish.tsv', 'refined.tsv'):
        with (old/name).open('rb') as f:
            expected = pins[f'capacity/{mode}/{name}']
            check(expected == file_digest(f, 'sha256').hexdigest(), 'changed '+name)
        if name not in ('exact-marks.tsv', 'exact-bounds.tsv', 'regions.json'):
            with (native/name).open('rb') as f:
                check(expected == file_digest(f, 'sha256').hexdigest(), 'changed premise '+name)
    total = [0]*4
    records = []
    values = iter(cases(data, old, with_bans=True))
    for before, prior, row, detail in zip(read(old, 'exact-bounds.tsv'), read(old, 'exact-marks.tsv'),
            read(native, 'exact-bounds.tsv'), read(native, 'exact-marks.tsv'), strict=True):
        b, c = int(row['box']), int(row['class'])
        for key in prior:
            check(prior[key] == detail['a18_upper' if key == 'upper' else key], 'changed '+key)
        for key in ('box', 'class', 'ways', 'intersection'):
            check(before[key] == row[key], 'changed '+key)
        check(row['exact'] == detail['upper'] and int(row['best']) ==
              min(int(row['intersection']), int(row['exact'])), 'changed result')
        after = [int(detail['a18_upper'])]*3
        if b in (3, 4, 6, 7):
            while True:
                case = next(values)
                if case[:2] == (b, c):
                    break
            after, pairs, overlap, placed = audit(detail, case[2], numbers(detail, 'excess'), *case[5:])
        else:
            check(detail['winning_events'] == '-' and detail['upper'] == prior['upper'], 'changed off panel')
        line = [int(row['ways'])*min(int(row['intersection']), v) for v in [int(prior['upper']), *after]]
        if b in (3, 4, 6, 7):
            records.append((mode, b, c, detail['gates'], pairs, overlap, placed, *line))
        total = [x+y for x, y in zip(total, line, strict=True)]
    check(len(records) == 6 and total[0] == int(json.loads((old/'regions.json').read_text())['upper'])
          and total[-1] == int(json.loads((native/'regions.json').read_text())['upper']), 'wrong ledger')
    output.mkdir(exist_ok=True, parents=True)
    table(output/f'd6-marked-{mode}.tsv', 'mode box class gates conditioned_pairs overlap placement a18 conditional third combined', records)
    table(output/f'd6-total-{mode}.tsv', 'mode a18 conditional third combined fraction', [(mode, *total, ratio(total[-1], total[0]))])
    dominance(native, mode, output)
    print(mode, total)


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('mode', choices=['reroot', 'palette'])
    p.add_argument('native', type=Path)
    p.add_argument('output', type=Path)
    p.add_argument('--data', type=Path, default=ROOT.parent/'ogi-phylo-results')
    a = p.parse_args()
    run(a.data, a.native, a.mode, a.output)
