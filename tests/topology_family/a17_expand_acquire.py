"""Retrospective d10 interventions using the verified A16 pooled grammar.

A missing production costs one. Min-plus inside and outside values tell
how many such purchases a pooled winner needs to display each new split.
The projection threshold is over named trees, before pooling state rows.
"""

from array import array
from collections import Counter
import json
from pathlib import Path
from sys import argv

from optimal import check


def historical(path, old):
    labels = []
    with path.open('rb') as stream:
        next(stream)
        for i, line in enumerate(stream):
            state, m, _, children = line.rstrip().split(b'\t')
            mask = int(m, 16)
            check(i == int(state), 'invalid historical state')
            labels.append(mask)
            if children != b'-':
                available = old.setdefault(mask, set())
                available.update(labels[int(token.partition(b'/')[0])] for token in children.split(b','))


def acquire(replay, out):
    folders = [replay / p for p in ('expansion/run/iterated', 'acceptance/fresh-iterated', 'pool/both')]
    reports = [json.loads((f / 'RESULT.json').read_text()) for f in folders]
    for key in ('mask_order', 'score', 'reference_sha256', 'observations_sha256'):
        check(all(r[key] == reports[0][key] for r in reports), f'different {key}')
    full = (1 << len(reports[0]['mask_order'])) - 1
    old = {}
    for folder in folders[:2]:
        historical(folder / 'closure.tsv', old)
        print(folder.name, 'known', sum(map(len, old.values())), flush=True)

    # Pack child IDs and the novelty bit, retaining no edge objects.
    bits = 29
    low = (1 << bits) - 1
    edges = array('Q')
    start = [0]
    masks, inside, reused, sizes = [], [], [], []
    infinity = full.bit_count() + 1
    with (folders[2] / 'closure.tsv').open('rb') as stream:
        next(stream)
        for i, line in enumerate(stream):
            state, mask, count, children = line.rstrip().split(b'\t')
            check(i == int(state) and i <= low, 'invalid pooled state')
            m = int(mask, 16)
            known = old.get(m, ())
            best, ways = 0, 1
            if children != b'-':
                best, ways = infinity, 0
                for token in children.split(b','):
                    x, y = map(int, token.split(b'/'))
                    new = masks[x] not in known
                    edges.append((x << (bits + 1)) | (y << 1) | new)
                    best = min(best, inside[x] + inside[y] + new)
                    if not new:
                        ways += reused[x] * reused[y]
            masks.append(m)
            inside.append(best)
            reused.append(ways)
            sizes.append(int(count))
            start.append(len(edges))
    roots = [i for i, m in enumerate(masks) if m == full]
    check(sum(sizes[i] for i in roots) == int(reports[-1]['named_count']), 'different pooled total')
    total = sum(reused[i] for i in roots)
    print('reused', total, 'edges', len(edges), flush=True)

    # Positive costs are measured on occurrences. The same named clade
    # cannot occur twice in any binary tree, so this counts distinct rights.
    outside = [infinity] * len(masks)
    above = [0] * len(masks)
    for i in roots:
        outside[i], above[i] = 0, 1
    minimum, support = {}, Counter()
    for i in reversed(range(len(masks))):
        other, weight = outside[i], above[i]
        check(other < infinity and weight, 'unreachable state')
        for k in range(start[i], start[i+1]):
            e = edges[k]
            x, y, new = e >> (bits + 1), e >> 1 & low, e & 1
            outside[x] = min(outside[x], other + new + inside[y])
            outside[y] = min(outside[y], other + new + inside[x])
            above[x] += weight * sizes[y]
            above[y] += weight * sizes[x]
            if new:
                key = masks[i], masks[x]
                cost = other + new + inside[x] + inside[y]
                minimum[key] = min(minimum.get(key, infinity), cost)
                support[key] += weight * sizes[x] * sizes[y]
    histogram = sorted(Counter(minimum.values()).items())
    print('new splits', histogram, flush=True)
    check(len(histogram) >= 2 and histogram[0][0] == 1, 'unexpected novel split strata')
    with (out / 'strata.tsv').open('w') as stream:
        print('minimum', 'splits', 'incidences', sep='\t', file=stream)
        for k, n in histogram:
            print(k, n, sum(support[m] for m, j in minimum.items() if j == k), sep='\t', file=stream)
    first = sorted((m for m in minimum if minimum[m] == 1), key=lambda m: (-support[m], m))
    top = set(first[:(len(first) + 19) // 20])
    batches = [top, set(first) - top, minimum.keys() - set(first)]
    with (out / 'acquisition.tsv').open('w') as stream:
        print('batch', 'added', 'min', 'max', 'incidences', sep='\t', file=stream)
        for i, keys in enumerate(batches, 1):
            costs = [minimum[m] for m in keys]
            print(i, len(keys), min(costs), max(costs), sum(support[m] for m in keys), sep='\t', file=stream)
            with (out / f'new{i}.tsv').open('w') as menu:
                print('parent\tleft\tright', file=menu)
                for parent, left in sorted(keys):
                    print(f'{parent:x}\t{left:x}\t{parent ^ left:x}', file=menu)
            with (out / f'batch{i}.list').open('w') as listing:
                for folder in folders[:2]:
                    print((folder / 'closure.tsv').resolve(), file=listing)
                for index in range(1, i + 1):
                    print((out / f'new{index}.tsv').resolve(), file=listing)


if __name__ == '__main__':
    acquire(Path(argv[1]), Path(argv[2]))
