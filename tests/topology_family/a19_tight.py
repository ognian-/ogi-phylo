#!/usr/bin/env python3
"""Independent all-family check after a19_tight.sh seals native predictions."""

from collections import Counter, defaultdict
from functools import cache
from hashlib import sha256
from itertools import combinations, product
from pathlib import Path
import csv
import json
import sys

from independent import hierarchy, replay
from optimal import check

REPO = Path(__file__).resolve().parents[2]
BASE = REPO / 'publication' / 'A19-plan'
COLD = Path('larch3-r21.e5SIe8JE/candidate/panels/validation/cold')
BASES = (1, 2, 4, 8)


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter='\t'))


def write(path, rows):
    with path.open('w') as f:
        out = csv.DictWriter(f, fieldnames=list(rows[0]), delimiter='\t', lineterminator='\n')
        out.writeheader()
        out.writerows(rows)


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def check_fields(row, **expected):
    for k, v in expected.items():
        check(str(row[k]) == str(v), (k, row[k], v))


# Keep entire four-cost Sankoff responses. This control deliberately avoids
# Fitch mask compression, tie minimization and the invariant-site shortcut.
@cache
def possible(children):
    if len(children) == 1:
        return children[0]
    outputs = set()
    for selection in range(1, 1 << (len(children) - 1)):
        a = tuple(x for j, x in enumerate(children) if selection >> j & 1)
        b = tuple(x for j, x in enumerate(children) if not selection >> j & 1)
        for x, y in product(possible(a), possible(b)):
            costs = tuple(u + v for u, v in zip(x, y))
            ceiling = 1 + min(costs)
            outputs.add(tuple(min(q, ceiling) for q in costs))
    return tuple(sorted(outputs))


def site_prices(columns, regions, rows):
    possible.cache_clear()
    leaves = {1 << i: i + 1 for i in range(len(columns[0]) - 1)}
    leaf_state = {b: (tuple(int(b != x) for x in BASES),) for b in BASES}
    check(len(columns) == len(rows), 'site cardinality')
    distinct = {}
    ranges = []
    for pos, (column, row) in enumerate(zip(columns, rows), 1):
        key = bytes(column)
        if key not in distinct:
            response = {m: leaf_state[column[j]] for m, j in leaves.items()}
            for m, children in regions.items():
                response[m] = possible(tuple(sorted(response[c] for c in children)))
            ua = BASES.index(column[0])
            prices = [v[ua] for v in response[(1 << len(leaves)) - 1]]
            distinct[key] = min(prices), max(prices)
        lo, hi = distinct[key]
        check_fields(row, site=pos, floor=len(set(column)) - 1, min=lo, max=hi)
        ranges.append((lo, hi))
    possible.cache_clear()
    return ranges


def bridges(columns, coords):
    # For every observed unit edge, delete it and recompute reachability.
    # This avoids using the producer's depth-first low-link algorithm.
    names = list(zip(*(columns[i] for i in coords)))
    observed = set(names)
    graph = {x: set() for x in observed}
    for x, y in combinations(observed, 2):
        if sum(a != b for a, b in zip(x, y)) == 1:
            graph[x].add(y)
            graph[y].add(x)

    def visit(x, forbidden=None):
        queue, seen = [x], {x}
        for v in queue:
            for w in graph[v] - seen:
                if v == x and w == forbidden:
                    continue
                queue.append(w)
                seen.add(w)
        return seen

    def pack(row):
        return sum(BASES.index(x) << (j * 2) for j, x in enumerate(row))

    pending, components, cuts = set(observed), 0, set()
    while pending:
        pending -= visit(next(iter(pending)))
        components += 1
    if components == 1:
        for x, edges in graph.items():
            for y in edges:
                if pack(x) >= pack(y):
                    continue
                side = visit(x, y)
                if y in side:
                    continue
                mask = sum(1 << j for j, z in enumerate(names[1:]) if (z in side) != (names[0] in side))
                if 1 < mask.bit_count() < len(names)-1:
                    cuts.add((pack(x), pack(y), mask))
    return len(observed)-1, components, cuts


# Branch on either endpoint of the first edge, independently of native
# maximum-degree include/omit branching. Memoize residual edge sets.
@cache
def minimum_cover(edges):
    if not edges:
        return 0
    return 1 + min(minimum_cover(tuple(e for e in edges if v not in e)) for v in edges[0])


def cross(x, y):
    return (x & y) and (x & ~y) and (y & ~x)


def unrestricted_chart(columns, parts, upper):
    # Matched ablation. Remove only sites invariant on *all* trees by the
    # repeated-letter test. Recompute the same upper-capped profile chart
    # without hierarchy-specific retirement. Keep no endpoints or counts.
    active, constant = [], 0
    for col in columns:
        freq = Counter(col)
        if sum(v > 1 for v in freq.values()) < 2:
            constant += len(freq) - 1
        else:
            active.append(col)
    n = len(columns[0]) - 1
    low = ((1 << (4 * len(active))) - 1) // 15

    def tip(i):
        return {sum(c[i] << (4 * j) for j, c in enumerate(active)): 0}

    def pair(a, b, out, ua=False):
        for x, u in a.items():
            for y, v in b.items():
                both = x & y
                diff = ~(both | both >> 1 | both >> 2 | both >> 3) & low
                cost = u + v + diff.bit_count()
                if cost + constant > upper:
                    continue
                key = 0 if ua else both | ((x | y) & (15 * diff))
                if cost < out.get(key, upper + 1):
                    out[key] = cost
        return len(a) * len(b)

    tables = {1 << j: tip(j+1) for j in range(n)}
    joins = states = peak = 0
    for m, children in parts.items():
        local = {1 << i: tables[c] for i, c in enumerate(children)}
        for mask in range(1, 1 << len(children)):
            if mask in local:
                continue
            table = local[mask] = {}
            anchor = mask & (mask - 1)
            sub = anchor
            while sub:
                joins += pair(local[mask ^ sub], local[sub], table)
                sub = (sub - 1) & anchor
            states += len(table)
            peak = max(peak, len(table))
        tables[m] = local[(1 << len(children))-1]
    result = {}
    joins += pair(tables[(1 << n)-1], tip(0), result, True)
    check(result[0] + constant == upper, 'unretired chart differs')
    return dict(unretired_sites=len(active), unretired_joins=joins, unretired_states=states, unretired_peak=peak)


def check_graph(folder, report, rows, columns, blocks, sites, masks):
    actual = defaultdict(set)
    for row in read(folder/'bridges.tsv'):
        actual[int(row['block'])].add((int(row['first']), int(row['second']), int(row['mask'], 16)))
    check(sum(map(len, actual.values())) == report['bridges'], 'duplicate bridges')
    covered = set()
    forced, paid, cuts, floor = [], [], [], []
    for i, (row, block) in enumerate(zip(rows, blocks)):
        coords = sites[i]
        check(not covered.intersection(coords) and len(set(coords)) == len(coords), 'coordinate overlap')
        covered.update(coords)
        f, components, found = bridges(columns, coords)
        check(found == actual[i], ('bridges', i))
        check_fields(block, ordinal=i, width=len(coords), distinct=f + 1, components=components)
        check_fields(row, block=i, floor=f, components=components, connectors=block['connectors'],
                     chart_gain=block['chart_gain'], sites=','.join(str(s + 1) for s in coords))
        cuts.append({z for _, _, z in found})
        floor.append(f)
        paid.append(block['connectors'] + block['chart_gain'])
        check((paid[i] > 0) == (components != 1), ('unexpected connector overlap', i))
        forced.append(components != 1 or any(cross(x, y) for x in cuts[i] for y in masks))
    edges = []
    for j in range(len(rows)):
        for i in range(j):
            witness = min(((a, b) for a in cuts[j] for b in cuts[i] if cross(a, b)), default=None)
            if witness is not None:
                edges.append((i, j, format(witness[1], 'x'), format(witness[0], 'x')))
    conflicts = read(folder/'range-conflicts.tsv')
    check(len(conflicts) == len(edges), 'conflict count')
    for values, row in zip(edges, conflicts):
        check(list(map(str, values)) == list(row.values()), ('conflict', values, row))
    graph = tuple((i, j) for i, j, *_ in edges)
    cover = {i for i, row in enumerate(rows) if int(row['cover'])}
    check(all(cover.intersection(e) for e in graph) and len(cover) == minimum_cover(graph), 'vertex cover')
    return cuts, floor, paid, forced, graph, covered


def price_graph(rows, report, columns, sites, intervals, floor, paid, forced, graph, covered):
    # Disjoint projection objective. Any precharged endpoint removes its
    # incident constraints. Compare every conditional bound, even failures.
    free = set(range(len(columns))) - covered
    plain = sum(floor) + sum(len(set(columns[j]))-1 for j in free)
    residual = report['minimum_changes'] - plain - sum(paid)
    check_fields(report, plain=plain, conflicts=len(graph), minimum_cover=minimum_cover(graph),
                 cover_lower=plain + sum(paid) + minimum_cover(graph),
                 guaranteed_tight=max(0, len(rows) - sum(v > 0 for v in paid) - residual))
    charges, neighbors = [], defaultdict(set)
    for i, j in graph:
        neighbors[i].add(j)
        neighbors[j].add(i)
    for i, (row, group, f) in enumerate(zip(rows, sites, floor)):
        lo = max(f, sum(intervals[s][0] for s in group))
        hi = sum(intervals[s][1] for s in group)
        check_fields(row, independent_min=lo, independent_max=hi,
                     independent='tight' if hi == f else 'loose' if lo > f else 'unresolved')
        demand = forced[i] or any(rows[j]['independent'] == 'tight' for j in neighbors[i])
        charges.append(max(lo, f + paid[i], f + int(demand)))
        check_fields(row, charge=charges[-1])
    charged = {i for i, f in enumerate(floor) if charges[i] > f}
    objective = sum(charges) + sum(intervals[s][0] for s in free)

    def pay(extra):
        remaining = tuple(e for e in graph if (charged | extra).isdisjoint(e))
        return objective + len(extra - charged) + minimum_cover(remaining)

    check_fields(report, conditioned_lower=pay(set()))
    for i, row in enumerate(rows):
        tight = 'excluded' if i in charged else pay(neighbors[i])
        loose = 'excluded' if row['independent'] == 'tight' else pay({i})
        def excluded(x):
            return x == 'excluded' or x > report['minimum_changes']
        expected = 'loose' if excluded(tight) else 'tight' if excluded(loose) else 'unresolved'
        check_fields(row, if_tight=tight, if_loose=loose, conditioned=expected)
        if expected != 'unresolved' and row['tight'] != 'unknown':
            check_fields(row, tight='none' if expected == 'loose' else 'all')


def inspect_family(case, data, report, source, parsed, columns, rows, sites, cuts, floor, paid, graph, masks):
    # Expand exact unordered child keys. Evaluate four Sankoff messages
    # per original site, packing byte lanes whose values never exceed n<128.
    phase, folder, relative = (('a3-b3', 'larch3-A3-B3.xtFmemtF/run', 'baseline/d7/dag.json')
                               if case == 'd7' else
                               ('a2-b2', 'larch3-A2-B2.lyA46Qke/baseline', f'{case}/dag.json'))
    pin = (REPO / 'publication' / f'benchmark-{phase}.sha256').read_text().splitlines()
    path = data / folder / relative
    check(f'{digest(path)}  {relative}' in pin, 'unrecognized family')
    dag = json.loads(path.read_text())
    for k in ('reference_sha256', 'observations_sha256', 'minimum_changes', 'mask_order', 'represented_trees'):
        check(dag[k] == report[k], ('family mismatch', case, k))
    check(dag['complete'], 'incomplete archive')
    obs, children, root, upper, _ = parsed
    n = len(obs)
    check(n < 127, 'byte lanes need spare top bit')
    live = [i for i, c in enumerate(columns) if len(set(c)) > 1]
    rank = {s: i for i, s in enumerate(live)}
    coords = [[rank[s] for s in group] for group in sites]
    ones = int.from_bytes(b'\x01' * len(live), 'little')
    high = ones * 128
    select = tuple(int.from_bytes(bytes(255 * int(columns[i][0] == b) for i in live), 'little') for b in BASES)

    def minimum(a, b):
        take_b = ((((a | high) - b) & high) >> 7) * 255
        return a ^ (take_b & (a ^ b))

    def combine(a, b):
        sums = tuple(x + y for x, y in zip(a, b))
        cap = minimum(minimum(sums[0], sums[1]), minimum(sums[2], sums[3])) + ones
        return tuple(minimum(x, cap) for x in sums)

    tags = {m: 1 << j for j, m in enumerate(sorted(set.union(set(masks), *cuts)))}
    ids = {name: j for j, name in enumerate(sorted(obs))}
    clades = [1 << j for j in range(n)]
    seen = [0] * n
    states = []
    state_id = {}

    def intern(x):
        if x not in state_id:
            state_id[x] = len(state_id)
            states.append(x)
        return state_id[x]

    values = [intern(tuple(int.from_bytes(bytes(columns[s][i] != b for s in live), 'little')
                           for b in BASES)) for i in range(1, n + 1)]

    @cache
    def merge(a, b):
        return intern(combine(states[a], states[b]))

    def join(x, y):
        key = min(x, y), max(x, y)
        if key not in ids:
            check(not (clades[x] & clades[y]), 'overlap')
            ids[key] = len(ids)
            clades.append(clades[x] | clades[y])
            seen.append(seen[x] | seen[y] | tags.get(clades[-1], 0))
            values.append(merge(values[x], values[y]))
        return ids[key]

    def witness(v):
        if not children[v]:
            return ids[source.names[v]]
        first, *rest = children[v]
        node = witness(first)
        for t in rest:
            node = join(node, witness(t))
        return node

    pools = []
    for i, v in enumerate(dag['nodes']):
        if 'taxon' in v:
            pool = {ids[v['taxon'].encode()]}
        else:
            pool = set()
            for a, b in v['choices']:
                check(a < i and b < i, 'cycle')
                pool.update(join(x, y) for x, y in product(pools[a], pools[b]))
        check(len({clades[x] for x in pool}) == 1, 'mixed support')
        pools.append(pool)
    trees = pools[dag['root']]
    w = witness(root)
    check(w in trees and len(trees) == int(report['represented_trees']), 'named family')
    required = sum(tags[m] for m in masks)
    check(all(clades[t] == (1 << n) - 1 and (seen[t] & required) == required for t in trees), 'omitted clade')

    @cache
    def score(i):
        costs = sum(x & s for x, s in zip(states[i], select)).to_bytes(len(live), 'little')
        check(sum(costs) == upper, 'Sankoff score')
        return costs

    def vector(cost):
        return tuple(sum(cost[j] for j in group) - f for group, f in zip(coords, floor))

    summaries = Counter((seen[t], score(values[t])) for t in trees)
    vectors = Counter()
    for (_, cost), count in summaries.items():
        vectors[vector(cost)] += count
    observed = vector(score(values[w]))
    retained = sum(count for v, count in vectors.items() if all(a or not b for a, b in zip(observed, v)))
    support = []
    for i, (row, f) in enumerate(zip(rows, floor)):
        counts = Counter()
        for v, count in vectors.items():
            counts[v[i]] += count
        check(min(counts) >= paid[i], 'connector contradiction')
        need = sum(tags[m] for m in cuts[i])
        passing = sum(count for (mask, _), count in summaries.items() if need & mask == need) if not paid[i] else 0
        check_fields(row, joint_min=f + min(counts), joint_max=f + max(counts), trees_tight=counts[0],
                     tight='none' if not counts[0] else 'all' if counts[0] == len(trees) else 'some',
                     bridge_survivors=passing)
        support.append(dict(dataset=case, **row, witness_excess=observed[i]))
    check(all(v[i] + v[j] for v in vectors for i, j in graph), 'double payment')
    control, = (r for r in read(BASE/'family-control.tsv') if r['dataset'] == case)
    check_fields(control, named=len(trees), block_vectors=len(vectors), witness_tight=observed.count(0),
                 site_vectors=len({cost for _, cost in summaries}), retained_if_witness_fixed=retained)
    return support, retained, digest(path)


def examine(case, work, data):
    sample = case.split('-')[0]
    folder = work/case
    solution = data/COLD/sample/'solution'
    report = json.loads((folder/'RESULT.json').read_text())
    receipt = json.loads((solution/'RESULT.json').read_text())
    proof = solution/'certificate/proof.txt'
    witness = solution/'witness.pb'
    check_fields(receipt, proof_sha256=digest(proof), witness_sha256=digest(witness))
    check_fields(report, proof_sha256=digest(proof), source_sha256=digest(witness))
    header, groups = replay.receipt(proof.read_text())
    source = replay.native(witness)
    parsed = replay.parse_tree(source, literal=True)
    obs, _, _, upper, _ = parsed
    for target in (report, receipt, header):
        replay.check_identity(target, obs, source.reference, source.reference_id)
    check_fields(report, minimum_changes=upper, leaves=len(obs), mask_order=[x.decode() for x in sorted(obs)])
    check_fields(header, lower_bound=upper, upper_bound=upper, multiblock_lower=report['multiblock'])
    blocks = groups['topology_certify_count_block']
    sites = [[] for _ in blocks]
    for r in groups['topology_certify_count_site']:
        group = sites[r['block']]
        check(r['ordinal'] == len(group), 'misordered site')
        group.append(r['site'] - 1)
    columns = [bytearray([1 << b'ACGT'.index(letter)]) * (len(obs) + 1) for letter in source.reference.upper()]
    for i, leaf in enumerate(sorted(obs), 1):
        for pos, mask in obs[leaf]:
            columns[pos - 1][i] = mask
    masks = [int(r['mask'], 16) for r in read(folder/'hierarchy.tsv')]
    parts = hierarchy(len(obs), masks)
    for r in read(folder/'hierarchy.tsv'):
        check_fields(r, arity=len(parts[int(r['mask'], 16)]))
    rows = read(folder/'ranges.tsv')
    check(len(rows) == len(blocks) == report['blocks'], 'block census')
    check_fields(report, forced_clades=len(masks)-1, max_arity=max(map(len, parts.values())),
                 connectors=sum(b['connectors'] for b in blocks), chart_gain=sum(b['chart_gain'] for b in blocks),
                 recorded_pairs=len(groups['topology_certify_count_pair']))
    cuts, floor, paid, forced, graph, covered = check_graph(folder, report, rows, columns, blocks, sites, masks)
    site_rows = read(folder/'site-ranges.tsv')
    if case.endswith('coarse'):
        check(not report['complete'] and 'represented_trees' not in report, 'fallback overclaimed')
        check(report['max_arity'] > report['arity_limit'], 'unexpected conservative mode')
        check(all((r['joint_min'], r['joint_max'], r['tight'], r['trees_tight'], r['bridge_survivors'])
                  == ('?', '?', 'unknown', '?', '?') for r in rows), 'fallback published unsupported quantities')
        intervals = [(int(r['min']), int(r['max'])) for r in site_rows]
        for (lo, hi), exact in zip(intervals, read(work/'d9/site-ranges.tsv')):
            check(lo <= int(exact['min']) <= int(exact['max']) <= hi, 'nonconservative fallback')
        for r, exact in zip(rows, read(work/'d9/ranges.tsv')):
            if r['conditioned'] != 'unresolved':
                check(exact['tight'] == ('all' if r['conditioned'] == 'tight' else 'none'), 'false fallback label')
        price_graph(rows, report, columns, sites, intervals, floor, paid, forced, graph, covered)
        return
    check(report['complete'], 'incomplete prediction')
    intervals = site_prices(columns, parts, site_rows)
    price_graph(rows, report, columns, sites, intervals, floor, paid, forced, graph, covered)
    check_fields(report, site_min=sum(v[0] for v in intervals),
                 invariant_cost=sum(lo for lo, hi in intervals if lo == hi),
                 variable=sum(lo != hi for lo, hi in intervals))
    support, retained, dag_pin = inspect_family(case, data, report, source, parsed, columns, rows, sites,
                                               cuts, floor, paid, graph, masks)
    baseline, = (r for r in read(BASE/'pre-summary.tsv') if r['dataset'] == case)
    independent = Counter(r['independent'] for r in rows)
    conditional = Counter(r['conditioned'] for r in rows)
    joint = Counter(r['tight'] for r in rows)
    check_fields(baseline, score=upper, clades=len(masks)-1, max_arity=report['max_arity'],
                 invariant_cost=report['invariant_cost'], variable=report['variable'], site_min=report['site_min'],
                 joins=report['joins'], states=report['states'], peak=report['peak'], blocks=len(rows),
                 fixed_tight=independent['tight'], fixed_loose=independent['loose'], open=independent['unresolved'],
                 all_tight=joint['all'], some_tight=joint['some'], never_tight=joint['none'])
    fields = ('minimum_changes represented_trees forced_clades max_arity site_min invariant_cost variable '
              'site_joins joins states peak joint_work blocks bridges conflicts plain connectors chart_gain '
              'recorded_pairs multiblock minimum_cover cover_lower conditioned_lower guaranteed_tight').split()
    summary = dict(dataset=case, **{k: report[k] for k in fields}, **unrestricted_chart(columns, parts, upper),
                   independent_open=independent['unresolved'],
                   conditioned_open=conditional['unresolved'], all=joint['all'], some=joint['some'], none=joint['none'],
                   retained_if_witness_fixed=retained)
    pins = dict(dataset=case, witness=report['source_sha256'], proof=report['proof_sha256'],
                observations=report['observations_sha256'], reference=report['reference_sha256'],
                predictions=digest(folder/'ranges.tsv'), hierarchy=digest(folder/'hierarchy.tsv'), family=dag_pin)
    return summary, support, pins


def main(work, data):
    lock = (work/'predictions.sha256').read_text().splitlines()
    names = {name for _, name in (line.split() for line in lock)}
    expected = {'RESULT.json', 'hierarchy.tsv', 'site-ranges.tsv', 'ranges.tsv', 'bridges.tsv', 'range-conflicts.tsv'}
    check(names == {f'{d}/{f}' for d in ('d7', 'd8', 'd9', 'd9-coarse') for f in expected}, 'prediction lock')
    for line in lock:
        sha, name = line.split()
        check(sha == digest(work/name), 'predictions changed')
    summary, support, pins, runtime = [], [], [], []
    for case in ('d7', 'd8', 'd9'):
        totals, rows, identities = examine(case, work, data)
        summary.append(totals)
        support.extend(rows)
        pins.append(identities)
        for stage in ('run', 'verify'):
            log = json.loads((work/f'{case}.{stage}.json').read_text())
            check(log['complete'], 'incomplete replay')
            runtime.append(dict(dataset=case, **log))
        print(case, totals, flush=True)
    examine('d9-coarse', work, data)
    check(len(support) == 393, 'missing records')
    check([(r['dataset'], r['block'], r['trees_tight']) for r in support if r['tight'] == 'some'] ==
          [('d7','12','7290'), ('d7','30','7290'), ('d7','84','10935'), ('d7','94','10935'),
           ('d8','33','54')], 'lost variable supports')
    for name, rows in (('summary', summary), ('blocks', support), ('pins', pins), ('runtime', runtime)):
        write(work/f'tight-{name}.tsv', rows)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
