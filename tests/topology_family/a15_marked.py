"""Recompute the marked d6 panel from the matching pinned A14 replay.

python3 -B tests/topology_family/a15_marked.py A14_REPLAY A15_OUTPUT [--data ARCHIVES]

Trust the A14 certificates for which interiors and exteriors survive. Read
the original observations and constraints to derive all new split events,
the moment bounds and the two-change exceptions independently. Combine with
the supplied overlap bounds, audited separately by a15_events_check.py. The companion
a15_marked_oracle.py checks the counting lemmas against literal small trees.
"""

import argparse
import csv
import hashlib
import json
from collections import Counter, defaultdict
from functools import cache, reduce
from itertools import permutations, product
from math import comb, prod
from operator import or_
from pathlib import Path

from a13_disjunction import rows
from a13_response_junction import Fitch
from a15_marked_oracle import f, relaxed
from boxes import constraints
from independent import hierarchy
from optimal import check
from projections import records
from strassen_regions import inputs

ROOT = Path(__file__).resolve().parents[2]
DEGREE = 9
BASES = (1, 2, 4, 8)
MARKED = ('box class ports vertices base questions blocked omitted edges rare '
          'prefix order interiors skeletons plain upper m0 m1 m2 m3 m4 m5 m6 m7 m8 m9 sites').split()
REFINED = 'box class ways previous forest conditional intersection'.split()


def bits(x):
    while x:
        yield x & -x
        x &= x - 1


def baseline(replay, output):
    current = json.loads((output / 'regions.json').read_text())
    mode = 'reroot' if current['reroot'] else 'palette'
    pins = (ROOT / 'publication/benchmark-a14-b14.sha256').read_text().splitlines()
    hashes = {path: h for h, path in map(str.split, pins)}
    for name in ('regional.tsv', 'regional-inputs.tsv', 'regional-rules.tsv', 'regions.tsv',
                 'replacements.tsv', 'pool.tsv', 'regions.json'):
        path = mode + '/' + name
        with (replay / path).open('rb') as stream:
            check(hashlib.file_digest(stream, 'sha256').hexdigest() == hashes[path],
                  f'unrecognized A14 {path}')
    prior = json.loads((replay / mode / 'regions.json').read_text())
    for key in ('source_sha256', 'premise_sha256', 'scope', 'score', 'reroot', 'candidates'):
        check(prior[key] == current[key], f'changed {key}')
    check(current['method'] in ('conditional', 'intersection'), 'missing marked panel')
    return current, replay / mode


def profiles(folder, fitch):
    """Expand one representative of each rule state, keeping only live roots."""
    tips, groups = {}, defaultdict(list)
    for row in rows(folder / 'regional.tsv'):
        chart = int(row['chart'])
        tips[chart] = tuple(bits(int(row['cut'], 16)))
        if row['status'] == 'keep':
            groups[row['entry']].append(tuple(int(row[k]) for k in ('node', 'score', 'trees')))
    wanted = {node for group in groups.values() for node, _, _ in group}
    roots, cells = {}, {}
    previous = None
    with (folder / 'regional-rules.tsv').open() as stream:
        for row in csv.DictReader(stream, delimiter='\t'):
            chart, node = int(row['chart']), int(row['node'])
            if chart != previous:
                cells.clear()
                previous = chart
            if row['splits'] == '-':
                tip = tips[chart][int(row['mask'], 16).bit_length() - 1]
                state, cost = fitch.leaves[tip], 0
            else:
                x, y = map(int, row['splits'].partition(',')[0].split('/'))
                state, cost = fitch.join(cells[x][0], cells[y][0])
                cost += cells[x][1] + cells[y][1]
            check(cost == int(row['score']), f'chart {chart} node {node} score')
            cells[node] = state, cost
            if node in wanted:
                roots[node] = state, cost, sum(tips[chart])
    calls = iter(rows(folder / 'regional-inputs.tsv'))
    result = {}
    for row in rows(folder / 'regions.tsv'):
        ports = {}
        for region, count in zip(row['regions'].split(','), row['kept'].split(','), strict=True):
            group = groups[next(calls)['entry']]
            mask = int(region, 16)
            check(all(roots[node][1:] == (price, mask) for node, price, _ in group) and
                  sum(n for _, _, n in group) == int(count), 'changed kept states')
            ports[mask] = (min(price for _, price, _ in group),
                           reduce(or_, (roots[node][0] for node, _, _ in group)), int(count))
        result[int(row['box'])] = ports
    check(next(calls, None) is None, 'leftover regional calls')
    return result


def contract(box, n, cut, regions, fitch):
    """Never identify equal-coloured terminals. Rank the original named ports."""
    required, banned = constraints(box, n)
    required = {r for r in required if r & cut == r}
    ports = regions.copy()
    occupied = sum(ports)
    for pair in sorted(required):
        if pair.bit_count() == 2 and not pair & occupied:
            state, changes = fitch.join(*(fitch.leaves[t] for t in bits(pair)))
            ports[pair] = changes, state, 1
            occupied |= pair
    for tip in bits(cut ^ occupied):
        ports[tip] = 0, fitch.leaves[tip], 1

    def project(values):
        for x in values:
            if x & cut != x or any(x & r not in (0, x, r) for r in required):
                continue
            y = sum(1 << i for i, port in enumerate(ports) if port & x == port)
            if y.bit_count() > 1:
                yield y

    check(sum(ports) == reduce(or_, ports) == cut, 'expected partition of cut')
    parts = hierarchy(len(ports), sorted(project(required)))
    return tuple(ports.values()), parts, set(project(banned))


@cache
def floor(palette):
    return min(u.bit_count() - 1 for u in range(1, 16) if all(u & z for z in palette))


def explanations(masks, parts, bans):
    """Enumerate both colours of the directed stem and all admissible splits."""
    edges = []
    for a, b in permutations(BASES, 2):
        if not a & masks[-1] or any(not (a | b) & z for z in masks):
            continue
        required = sum(1 << i for i, z in enumerate(masks[:-1]) if not a & z)
        wild = [1 << i for i, z in enumerate(masks[:-1]) if z & a and z & b]
        if len(wild) > 8:
            return None, 1
        for subset in product((False, True), repeat=len(wild)):
            side = required + sum(v for v, take in zip(wild, subset) if take)
            if side in bans:
                continue
            if side.bit_count() < 2 or side in parts:
                return None, 0
            if any(side & x not in (0, x, side) for x in parts):
                continue
            parent = min((x for x in parts if x & side == side), key=int.bit_count)
            children = parts[parent]
            slots = sum(1 << i for i, c in enumerate(children) if c & side)
            # Include the parent stem. Break half-size ties away from that stem.
            full = (1 << (len(children) + 1)) - 1
            edges.append((parent, min((slots, full ^ slots), key=int.bit_count)))
    return edges, 0


@cache
def factors(n, weights):
    return relaxed(n, dict(weights), DEGREE)


def panel(ports, parts, bans, price, exterior, unpack, ceiling):
    costs, states, counts = zip(*ports)
    base = sum(costs) + price
    interiors = prod(counts)
    total = prod(f(len(children)) for children in parts.values())
    largest = max(parts.values(), key=len)
    representatives = [(child & -child).bit_length() - 1 for child in largest] + [-1]
    asked = blocked = omitted = 0
    events, rare = Counter(), []
    for site, masks in enumerate(zip(*map(unpack, states), exterior, strict=True), 1):
        extra = floor(frozenset(masks))
        base += extra
        if extra != 1:
            continue
        edges, skipped = explanations(masks, parts, bans)
        omitted += skipped
        if edges is None:
            continue
        asked += 1
        blocked += int(not edges)
        events.update(edges)
        freq = Counter(masks[i] for i in representatives)
        a, b = sorted((freq[x] for x in BASES), reverse=True)[:2]
        if b >= 5:
            # Lift a two-colour restriction to all labelled extensions.
            lifts, rem = divmod(total, f(a + b - 1))
            check(not rem, 'nonintegral extension count')
            rare.append((lifts * f(a) * f(b) * (2 * (a + b) - 5), site))

    moments = Counter({0: 1})
    for vertex, children in parts.items():
        w = tuple(sorted((s, m) for (v, s), m in events.items() if vertex == v))
        factor = factors(len(children) + 1, w)
        new = Counter()
        for i, j in product(moments, factor):
            if i + j <= DEGREE:
                new[i + j] += moments[i] * factor[j]
        moments = new
    check(moments[0] == total, 'wrong unmarked count')

    rare.sort()
    candidates = [(total, 0, 0)]
    exceptions = 0
    for prefix in range(len(rare) + 1):
        if prefix:
            exceptions += rare[prefix - 1][0]
        threshold = base + asked + prefix - ceiling
        for j in range(1, min(threshold, DEGREE) + 1):
            bound = exceptions + moments[j] // comb(threshold, j)
            candidates.append((bound, prefix, j))
    best, prefix, order = min(candidates)
    plain = min(cost for cost, k, _ in candidates if not k)
    return dict(ports=len(ports), vertices=len(parts), base=base, questions=asked,
                blocked=blocked, omitted=omitted, edges=len(events), rare=len(rare),
                prefix=prefix, order=order, interiors=interiors, skeletons=total,
                plain=plain, upper=best * interiors, sites=','.join(str(s) for _, s in rare),
                **{f'm{i}': moments[i] for i in range(DEGREE + 1)})


def key(row):
    return int(row['box']), int(row['class'])


def audit(replay, output, data):
    report, folder = baseline(replay, output)
    n, columns, boxes, _, cut = inputs(data / 'larch3-r21.e5SIe8JE',
                                      data / 'larch3-A13-B13.Qmik1IPg/run/all')
    fitch = Fitch(columns)
    groups = profiles(folder, fitch)
    classes = {}
    for row in rows(folder / 'pool.tsv'):
        cls = int(row['class'])
        if cls:
            exterior = tuple(int(z, 16) or col[0] for z, col in
                             zip(row['joint_masks'], columns, strict=True))
            info = int(row['price']), exterior
            check(classes.setdefault(cls, info) == info, 'inconsistent exterior class')

    @cache
    def unpack(state):
        return tuple(int(z, 16) for z in format(state, f'0{len(columns)}x'))

    @cache
    def skeleton(box):
        return contract(boxes[box], n, cut, groups[box], fitch)

    active = [r for r in rows(folder / 'replacements.tsv') if int(r['combined_gap']) == 0]
    marked = records(output / 'distinguish.tsv', MARKED)
    composed = records(output / 'refined.tsv', REFINED)
    by_method = defaultdict(Counter)
    seen = set()
    for prev, actual, refined in zip(active, marked, composed, strict=True):
        box, cls = k = key(prev)
        check(k not in seen and k == key(actual) == key(refined), f'wrong panel row {k}')
        seen.add(k)
        derived = panel(*skeleton(box), *classes[cls], unpack, report['score'])
        derived.update({'box': box, 'class': cls})
        check(derived.keys() == actual.keys(), f'unexpected fields at {k}')
        for name, value in derived.items():
            check(str(value) == actual[name], f'{k} {name} expected {value}, got {actual[name]}')

        ways, old = int(prev['ways']), int(prev['retained'])
        check((ways, old) == (int(refined['ways']), int(refined['previous'])), f'weight at {k}')
        newer, forest = min(derived['upper'], old), int(refined['forest'])
        check(0 <= forest <= old and int(refined['conditional']) == newer and
              int(refined['intersection']) == min(forest, newer), f'composition at {k}')
        by_method['minimum_placement'][box] += ways * old
        by_method['conditional'][box] += ways * newer
        by_method['overlap_forest'][box] += ways * forest
        by_method['intersection'][box] += ways * min(forest, newer)
    check(len(seen) == 552, 'incomplete d6 panel')
    methods = {}
    for row in records(output / 'uppers.tsv', 'method upper denominator boxes'.split()):
        name = row['method']
        check(name not in methods and row['denominator'] == report['candidates'], f'bad {name} row')
        methods[name] = int(row['upper'])
        if name in by_method:
            amounts = by_method[name]
            check(methods[name] == sum(amounts.values()) and int(row['boxes']) == len(+amounts),
                  f'weighted total for {name}')
    expected = {'minimum_placement', 'conditional'}
    if report['method'] == 'intersection':
        expected.update(('overlap_forest', 'intersection'))
    check(expected <= methods.keys() and methods[report['method']] == int(report['upper']),
          'final count')
    print(f'd6 {folder.name} verified {len(seen)} rows on {len({b for b, _ in seen})} boxes')
    print(f'conditional {methods["conditional"]}  final {report["upper"]}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('replay', type=Path)
    parser.add_argument('output', type=Path)
    parser.add_argument('--data', type=Path, default=ROOT.parent / 'ogi-phylo-results')
    args = parser.parse_args()
    audit(args.replay, args.output, args.data)
