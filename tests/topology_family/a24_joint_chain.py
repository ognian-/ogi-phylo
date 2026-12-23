"""Measure complementary evidence in box 3's existing leading price cell."""
import json
from pathlib import Path
from collections import Counter

import a24_d2 as triple
from a21_joint_profiles import local
from a23_d2 import text, invoke
from a23_joint_mixed import job, check, encode, setup
from a24_joint_exchange import replace, SECOND


def parameters(data, exchange, xy='124'):
    row, stages = job(data, 3, 'm' if xy == '124' else 'mx218_1167')
    marks = [stages[int(i)-1] for i in xy]
    owner = marks[0]['mark'][0]
    weights = tuple(len(g['remove']) for g in marks)
    check(weights == ((1, 1, 2) if xy == '124' else (1, 2, 1)) and all(t['mark'][0] == owner for t in marks), 'wrong chain')
    if exchange:
        old, _ = job(data, 3, '')
        changed = {s for (s, _, x), (_, _, y) in zip(old['probes'], row['probes']) if x != y}
        check(not changed.intersection(k for pair in SECOND for k in pair), 'reused activation')
        row = replace(row, marks, SECOND)
    return row, owner, marks, weights


def solve(data, out, tool, triple_tool, case, mib=3000):
    box, xy, budget, terms = case.split('-')
    check(box == '3' and xy in ('124', '347') and terms in ('0', '2'), 'bad three-mark job')
    row, owner, marks, weights = parameters(data, int(terms), xy)
    result = Counter({(0, 0, 0, 0): row['factor']})
    for part, junction in setup(row).items():
        n, pivot, _ = junction
        _, grants = encode(junction, None)
        if part == owner:
            def code(j):
                first, second, fourth = (local(*m['mark'][1:], j) for m in marks)
                if xy == '347' and first != 3:
                    first = 3-first
                return triple.PALETTE.index((3 if second == 3 else 3-second, first, fourth))
            labels = [code(j) for j in range(n+1)]
            labels[pivot], labels[n] = labels[n], labels[pivot]
            # Budget one on 347 measures the slice with zero excess on
            # axis 7. A larger computational weight selects this slice.
            third = 2 if xy == '347' and int(budget) == 1 else weights[2]
            raw = triple.text(labels, grants, (weights[1], weights[0], third), int(budget),
                              len(row['probes']), mib=mib)
            swapped, work = triple.invoke(triple_tool, raw)
            counts = {(c, i, j, k): value for (c, j, i, k), value in swapped.items()}
        else:
            labels = [0]*(n+1)
            raw = text(labels, grants, 1, 1, 0, len(row['probes']), True)
            counts, work = invoke(tool, raw, forced=True)
        print(case, work, flush=True)
        previous, result = result, Counter()
        for left, v in previous.items():
            for right, w in counts.items():
                result[tuple(x+y for x, y in zip(left, right))] += v*w
    hist = [[*k, v] for k, v in sorted(result.items()) if v]
    (out/f'{case}.json').write_text(json.dumps(hist)+'\n')


if __name__ == '__main__':
    import sys
    solve(*map(Path, sys.argv[1:5]), sys.argv[5], int(sys.argv[6]))
