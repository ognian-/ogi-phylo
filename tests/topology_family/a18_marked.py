"""Reconstruct every mixed volume and d6 bound from pinned A17 records.

python3 -B tests/topology_family/a18_marked.py MODE RUN OUTPUT [--data DATA]
"""
from argparse import ArgumentParser
from collections import Counter
from functools import cache, lru_cache
from hashlib import file_digest
from itertools import accumulate, combinations, product
from math import comb
from pathlib import Path
import json

from a17_marked import ROOT, cases, check, explanations, f, read
from a17_marked_pilot import distribution

LAST = 4


def restrictions(columns, parts, bans):
    """Expand edge explanations to global clades. Keep all compatible pairs."""
    edges = Counter()
    for states in columns.values():
        for node, x in explanations(states, parts, bans)[0]:
            slots = parts[node]
            if x >> len(slots):
                x ^= (2 << len(slots)) - 1
            side = sum(s for i, s in enumerate(slots) if x >> i & 1)
            check(side.bit_count() >= 2 and side not in parts, 'fixed explanation')
            edges[side] += 1
    yield (), 0, 0
    for side, w in edges.items():
        yield (side,), w, comb(w, 2)
    for (x, a), (y, b) in combinations(edges.items(), 2):
        if x & y in (0, x, y):
            yield (x, y), 0, a * b


def hierarchy(cuts, selected):
    """Postorder of all original and selected clades."""
    free = {}
    out = []
    for side in sorted((*cuts, *selected), key=int.bit_count):
        children = [x for x in free if x & side]
        direct = side - sum(children)
        inputs = tuple(free.pop(x) for x in children)
        free[side] = len(out)
        out.append((direct, (inputs, direct.bit_count())))
    check(len(free) == 1, 'root missing')
    return tuple(out)


@cache
def names(red, blue, n):
    copies, rem = divmod(f(n), f(red+blue))
    check(not rem, 'nonintegral lift')
    return tuple((mask, cost, q * copies) for mask, cost, q in distribution(red, blue) if cost <= LAST)


@lru_cache(maxsize=80000)
def profile(red, blue, n, children):
    if not children:
        return names(red, blue, n)
    result = Counter()
    for choices in product(*children):
        paid = sum(entry[1] for entry in choices)
        if paid > LAST:
            continue
        a, b, weight = red, blue, 1
        for mask, _, mass in choices:
            a += mask == 1
            b += mask == 2
            weight *= mass
        for mask, cost, count in names(a, b, n + len(children)):
            if paid+cost <= LAST:
                result[mask, paid+cost] += count * weight
    return tuple((u, j, count) for (u, j), count in result.items())


@lru_cache(maxsize=180000)
def curve(signature, exterior):
    seen = []
    for (inputs, n), a, b in signature:
        seen.append(profile(a, b, n, tuple(seen[j] for j in inputs)))
    freq = [0] * (LAST + 2)
    for mask, cost, count in seen[-1]:
        freq[cost + (not mask & exterior)] += count
    return tuple(accumulate(freq))[2:LAST+1]


def colors(states):
    # All seven alphabet quotients, including dominated ones.
    splits = set()
    for partition in range(1, 8):
        red = sum(1 << i for i, x in enumerate(states) if x & partition == x)
        blue = sum(1 << i for i, x in enumerate(states) if not x & partition)
        if min(red.bit_count(), blue.bit_count()) >= 3:
            splits.add(tuple(sorted((red, blue))))
    return splits


def reconstruct(parts, columns, bans, moments):
    stem = max(parts) + 1
    plans = [(hierarchy(parts, selected), u, v)
             for selected, u, v in restrictions(columns, parts, bans)]
    result = []
    for site, states in columns.items():
        volumes = {}
        for red, blue in colors(states):
            threshold = min(red.bit_count(), blue.bit_count())
            outside = 1 if red & stem else 2 if blue & stem else 3
            bounds = [[0] * (LAST-1) for _ in range(3)]
            for i, (plan, one, two) in enumerate(plans):
                if i and threshold < 8:
                    break
                key = tuple((inputs, (direct & red).bit_count(), (direct & blue).bit_count())
                            for direct, inputs in plan)
                counts = curve(key, outside)
                if i == 0:
                    bounds[0] = counts
                elif one:
                    for j, q in enumerate(counts):
                        bounds[1][j] += q * one
                        bounds[2][j] += q * two
                else:
                    for j, q in enumerate(counts):
                        bounds[2][j] += q * two
            for t in range(2, min(LAST+1, threshold)):
                row = volumes.setdefault(t, {})
                for degree in range(3 if threshold >= 8 else 1):
                    q = bounds[degree][t-2]
                    check(0 <= q <= moments[degree], 'bad restricted moment')
                    row[degree] = min(row.get(degree, q), q)
        for t, row in sorted(volumes.items()):
            result.append((site, t, *row.values()))
    return result


def pins(data, mode, native):
    prior = data / 'larch3-A17-B17.qrfvZtIE/capacity' / mode
    pins = dict(line.split()[::-1] for line in
                (ROOT / 'publication/benchmark-a17-b17.sha256').read_text().splitlines())
    same = ('regional.tsv', 'regional-inputs.tsv', 'regional-rules.tsv', 'pool.tsv',
            'regions.tsv', 'distinguish.tsv', 'refined.tsv')
    for name in (*same, 'regions.json', 'exact-bounds.tsv', 'exact-marks.tsv', 'uppers.tsv'):
        with (prior / name).open('rb') as stream:
            digest = file_digest(stream, 'sha256').hexdigest()
        check(digest == pins[f'capacity/{mode}/{name}'], 'changed A17 premise ' + name)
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


def inspect(mode, native, data, output):
    prior, previous, current = pins(data, mode, native)
    n = 0
    output.mkdir(parents=True, exist_ok=True)
    for case, row in zip(cases(data, prior, with_bans=True), read(native, 'exact-marks.tsv'), strict=True):
        box, cls, a15, marks, bounds, parts, columns, bans = case
        for key in marks:
            check(row[key if key != 'upper' else 'a17_upper'] == marks[key],
                  f'changed A17 {key} at {box} {cls}')
        moments = list(map(int, marks['moments'].split(',')))
        events = reconstruct(parts, columns, bans, moments)
        observed = [tuple(map(int, item.split('/'))) for item in row['mixed_events'].split(',') if item]
        check(events == observed, ('mixed volume', box, cls, list(set(events) ^ set(observed))[:2]))
        n += 1
        if n <= 10 or n % 50 == 0:
            print(n, box, cls, curve.cache_info())
    check(n == 552, 'missing rows')
    print(mode, 'reconstructed all', n, 'mixed event rows')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('mode', choices=['reroot', 'palette'])
    parser.add_argument('run', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    inspect(args.mode, args.run, args.data, args.output)
