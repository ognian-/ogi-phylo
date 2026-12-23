"""Move one potential credit to a conditional residual split on a second site."""
from collections import Counter
from copy import deepcopy
from pathlib import Path
import json

from a20_d2_once import setup
from a21_joint_run import check, marked_tips
from a22_d2 import encode
from a23_d2 import text, invoke
from a23_joint_mixed import local_masks, job
from a24_joint_witness import projected

SECOND = [(457, 337), (157, 788)]
TRADES = [(427, 1042), (424, 862), (926, 23), (214, 1179),
          (340, 535), (550, 274), (655, 1171)]


def residual(slots, masks, split):
    """Enumerate all one-change exterior completions respecting the mixed side."""
    n = len(slots)-1
    full = (1 << (n+1))-1
    x = sum(1 << i for i, t in enumerate(slots) if t & split)
    check(sum(v for i, v in enumerate(slots) if x >> i & 1) == split, 'partial split')
    if x.bit_count() > (n+1)//2:
        x ^= full
    for color in range(1, 8):
        a, b, mixed = local_masks(masks, slots, color)
        if not a & x or not b & x:
            continue
        a &= ~x
        b &= ~x
        if min(a.bit_count(), b.bit_count()) < 2:
            continue
        free = full ^ (a | b | x)
        check(free.bit_count() <= 4, 'wide exterior')
        clades = set()
        u = free
        while True:
            for t in (a | u, a | u | x):
                t = t ^ full if t >> n else t
                clades.add(sum(s for i, s in enumerate(slots) if t >> i & 1))
            if not u:
                return clades
            u = (u-1) & free
    raise AssertionError('no mixed path')


def replace(row, stages, trades):
    """All debits, compensations and paid marks must represent distinct sites."""
    out = deepcopy(row)
    sites = {s: (m, c) for s, m, c in out['probes']}
    charged = [s for group in stages for s in group['remove']]
    charged.extend(s for pair in trades for s in pair)
    check(len(charged) == len(set(charged)), 'double debit')
    owner = stages[0]['mark'][0]
    children = dict(out['parts'])[owner]
    existing = dict(dict(row['events'])[owner])
    changes = Counter()
    for i, j in trades:
        _, previous = sites[i]
        masks, inactive = sites[j]
        check(previous and not inactive, 'invalid transfer')
        slots = children + [((1 << len(masks))-1) ^ owner]
        check(set(previous) <= existing.keys(), 'wrong trigger owner')
        changes.subtract(previous)
        options = set()
        for split in previous:
            options.update(residual(slots, masks, split))
        previous[:] = sorted(options)
        changes.update(previous)
    cuts = Counter(existing)
    cuts.update(changes)
    check(min(cuts.values()) >= 0, 'unmatched debit')
    out['events'] = [(node, sorted((+cuts).items()) if node == owner else items)
                     for node, items in out['events']]
    return out


def chart(data, out, tool, case):
    box, xy, budget, terms = case.split('-')
    if box == '3':
        check(xy == '12' and int(terms) == len(SECOND), 'unknown secondary job')
        base, groups = job(data, 3, 'm')
        old, _ = job(data, 3, '')
        changed = {s for (s, _, x), (_, _, y) in zip(old['probes'], base['probes']) if x != y}
        check(not changed.intersection(k for pair in SECOND for k in pair), 'reused activation')
        row = replace(base, groups[:2], SECOND)
        owner = groups[0]['mark'][0]
        axes = [g['mark'][1:] for g in groups[:2]]
        check([len(g['remove']) for g in groups[:2]] == [1, 1], 'weights')
        result = Counter({(0, 0, 0, 0): row['factor']})
        for part, junction in setup(row).items():
            labels, grants = encode(junction, axes if part == owner else None)
            raw = text(labels, grants, 1, 1, int(budget) if part == owner else 0,
                       len(row['probes']), True, mib=5290)
            local, work = invoke(tool, raw, forced=True)
            print(case, work, flush=True)
            previous, result = result, Counter()
            for left, v in previous.items():
                for right, w in local.items():
                    result[tuple(x+y for x, y in zip(left, right))] += v*w
        hist = [[*k, v] for k, v in sorted(result.items()) if v]
        (out/f'{case}.json').write_text(json.dumps(hist)+'\n')
        return
    check(box == '107' and int(terms) <= len(TRADES), 'invalid exchange')
    old, groups = projected(data)
    marks = [groups[int(i)-1] for i in xy]
    row = replace(old, marks, TRADES[:int(terms)])
    marked_tips(row, marks)
    owner = marks[0]['mark'][0]
    junction = setup(row)[owner]
    weights = tuple(len(g['remove']) for g in marks)
    if xy == '12':
        labels, grants = encode(junction, [m['mark'][1:] for m in marks])
        raw = text(labels, grants, *weights, int(budget), len(row['probes']), True, mib=4096)
        result, work = invoke(tool, raw, forced=True)
    else:
        import a24_d2 as triple
        check(xy == '124', 'bad chain')
        old, labels, _, expected = triple.inputs(data)
        n, pivot, _ = setup(old)[owner]
        labels[pivot], labels[n] = labels[n], labels[pivot]
        pivot = junction[1]
        labels[pivot], labels[n] = labels[n], labels[pivot]
        _, grants = encode(junction, None)
        check(weights == expected, 'wrong chain')
        raw = triple.text(labels, grants, weights, int(budget), len(row['probes']))
        result, work = triple.invoke(tool, raw)
    print(case, work, flush=True)
    hist = [[*k, v*row['factor']] for k, v in sorted(result.items()) if v]
    (out/f'{case}.json').write_text(json.dumps(hist)+'\n')


if __name__ == '__main__':
    import sys
    chart(*map(Path, sys.argv[1:4]), sys.argv[4])
