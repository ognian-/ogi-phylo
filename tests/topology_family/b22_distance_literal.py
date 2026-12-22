"""Enumerate literal five-port windows in padded binary trees.

Represent the old tree as an undirected adjacency list. The four moved
ports can be either leaves or internal components. Enumerate resolutions
by matchings on the five ports, independently of the sweep's swap order.
"""
import argparse
from collections import Counter, defaultdict
from functools import cache
from itertools import combinations
from pathlib import Path
import subprocess

from b20_distance_literal import check, encode
from b20_distance_report import emit, records
from b21_distance_literal import expansion


def moves():
    edges = list(combinations(range(5), 2))
    matchings = [frozenset((a, b)) for a, b in combinations(edges, 2) if not set(a) & set(b)]
    old = frozenset(((0, 1), (2, 3)))
    paths = [(u, v) for u in matchings if len(old & u) == 1 for v in matchings
             if len(u & v) == 1 and not old & v]
    check(len(matchings) == 15 and len(paths) == len({v for _, v in paths}) == 8,
          'wrong matching enumeration')
    return old, paths


OLD, PATHS = moves()


@cache
def price(ports, matching):
    # Dynamic programming over the central ancestral state. Each
    # incident component supplies a unit penalty for a mask miss.
    missing, = set(range(5)).difference(*(set(pair) for pair in matching))
    bases = (1, 2, 4, 8)
    return min((not h & ports[missing]) +
               sum(min((not x & ports[a]) + (not x & ports[b]) + (x != h) for x in bases)
                   for a, b in matching) for h in bases)


@cache
def row(ports):
    base = price(ports, OLD)
    changed = [(price(ports, u)-base, price(ports, v)-base) for u, v in PATHS]
    active = max(sum(bool(b & value) for value in ports) for b in (1, 2, 4, 8)) < 4
    check(active or all(not a and not b for a, b in changed), 'invalid common-port rule')
    return changed, active


def tally(tree, path):
    lines = (path/'obs.txt').read_text().splitlines()
    n, width = map(int, lines[0].split())
    columns = Counter(zip(*lines[1:]))
    weights = list(columns.values())
    graph, parent = defaultdict(list), {}
    nodes = []

    def attach(a, b):
        graph[a].append(b)
        graph[b].append(a)
        parent[b] = a

    def append(t):
        if isinstance(t, int):
            return t
        v = n+len(nodes)
        nodes.append(v)
        for child in t:
            attach(v, append(child))
        return v

    attach(-1, append(tree))

    @cache
    def mask(start, end):
        if end < n:
            return tuple(int(col[end+1], 16) for col in columns)
        a, b = [mask(end, u) for u in graph[end] if u != start]
        return tuple(x & y or x | y for x, y in zip(a, b))

    tally = dict(chain=Counter(), balanced=Counter())
    for center in nodes:
        for x, y in combinations((v for v in graph[center] if v >= n), 2):
            r = tally['chain' if parent[center] in (x, y) else 'balanced']
            r['windows'] += 1
            tips = [mask(v, b) for v in (x, y) for b in graph[v] if b != center]
            tips += [mask(center, b) for b in graph[center] if b not in (x, y)]
            check(len(tips) == 5, 'wrong physical port count')
            entries = [row(p) for p in zip(*tips)]
            if not any(j < 0 for change, _ in entries for _, j in change):
                continue
            r['full'] += 1
            r['active'] += sum(w for w, (_, active) in zip(weights, entries) if active)
            r['all'] += width
            for i in range(8):
                step = sum(w*change[i][0] for w, (change, _) in zip(weights, entries))
                final = sum(w*change[i][1] for w, (change, _) in zip(weights, entries))
                r['negative'] += final < 0
                r['zero'] += final == 0
                if final == 0:
                    r['via_630'] += step == 1
                    r['via_631plus'] += step >= 2
                    r['peak_excess'] = max(r['peak_excess'], step)
    return tally


def compare(path, args, source, grammar, count):
    request = [source/'obs.txt', grammar, str(count)]
    for binary, extra, name in [(args.old, [], 'old'), (args.packed, [path/'shapes.tsv'], 'packed')]:
        with (path/(name+'.tsv')).open('wb') as stream:
            subprocess.run([binary, *request, *extra], stdout=stream, check=True)
    check((path/'old.tsv').read_bytes() == (path/'packed.tsv').read_bytes(), 'different raw sweep')
    return records(path/'shapes.tsv')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ('old', 'packed', 'expand', 'out'):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    b = ((0, 1), (2, 3))
    c = (((0, 1), 2), 3)
    cases = dict(chain=(c, (3, 5, 10)), balanced=(b, (3, 5, 13)),
                 uphill_chain=(c, (3, 9, 9)*2), uphill_balanced=(b, (3, 5, 5)*2),
                 stable_chain=(c, (3, 7)), stable_balanced=(b, (3, 12)),
                 tie_chain=(c, (3, 10)), tie_balanced=(b, (3, 6)*3),
                 branch=((((0, 1), 2), ((3, 4), 5)), (3, 21, 33, 42, 59, 61)))
    results = []
    for name, (tree, patterns) in cases.items():
        path = args.out/name
        path.mkdir()
        padded = encode(path, tree, patterns)
        oracle = tally(padded, path)
        records_ = compare(path, args, path, path/'grammar.tsv', 1)
        check([t['shape'] for t in records_] == ['balanced', 'chain'], 'missing shapes')
        summed = Counter()
        for item in records_:
            shape = item['shape']
            obs = oracle[shape]
            for key in ('windows', 'full', 'active', 'all', 'negative', 'zero',
                        'via_630', 'via_631plus', 'peak_excess'):
                check(int(item[key]) == obs[key], f'{name} {shape} {key} {item[key]} != {obs[key]}')
            check(item['sample_negative'] == item['negative'] and
                  item['zero'] == item['sample_zero'] == item['stable_zero'], 'single exterior')
            summed.update(obs)
        results.append(dict(case=name, **{k:summed[k] for k in ('windows', 'full', 'active', 'all',
                                                                'negative', 'zero', 'via_630', 'via_631plus')}))
    check(any(r['negative'] for r in results) and any(r['full'] == 0 for r in results),
          'missing strict or stable fixture')
    check(any(r['via_630'] for r in results) and any(r['via_631plus'] for r in results),
          'missing uphill tie')
    emit(args.out/'literal.tsv', results)
    source = args.out/'chain'
    summary = expansion(args.expand, source, args.out)
    emit(args.out/'expanded.tsv', [summary])
    compare(args.out, args, source, args.out/'raw.tsv', 2)


if __name__ == '__main__':
    main()
