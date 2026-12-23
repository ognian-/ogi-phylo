"""Measure directional Fitch costs on the large junction after exact grant elimination."""
from collections import Counter
from copy import deepcopy
from functools import cache
from pathlib import Path
import json
import subprocess

import a24_d2 as triple
from a20_d2_once import setup, forbids
from a21_joint_profiles import local
from a22_d2 import encode
from a23_d2 import text, invoke
from a23_joint_mixed import job, check, marked_tips
from a24_joint_exchange import TRADES, replace
from a24_joint_witness import projected


@cache
def source(data, b):
    if b == 103:
        return job(data, b, '')
    if b == 107:
        return projected(data)
    if b == 3:
        return job(data, b, 'mx218_1167')
    return job(data, b, 'm')


def simplify(row, marks):
    """A clipped score of one recovers a site bit exactly iff all completions grant it."""
    owner = marks[0]['mark'][0]
    ch = dict(row['parts'])[owner]
    n = len(ch)
    sites = {s: set(c) for s, m, c in row['probes']}
    remove = []
    for mark in marks:
        other, x, y = mark['mark']
        check(other == owner, 'inconsistent owner')
        possible = {sum(v for j, v in enumerate(ch) if t >> j & 1)
                    for t in forbids(n, x, y)}
        remove.append([s for s in mark['remove'] if sites[s] == possible])
    erased = {s for q in remove for s in q}
    fresh = deepcopy(row)
    changes = Counter()
    for site, _, options in fresh['probes']:
        if site in erased:
            changes.update(options)
            options.clear()
    totals = Counter(dict(dict(row['events'])[owner]))
    totals.subtract(changes)
    check(min(totals.values()) >= 0, 'unidentified mark grant')
    fresh['events'] = [(p, sorted((+totals).items()) if p == owner else cuts)
                       for p, cuts in fresh['events']]
    return setup(fresh)[owner], tuple(map(len, remove))


def request(data, name, mib):
    box, xy, budget, weight, swap = name.split('-')
    b, h, k = map(int, (box, budget, swap))
    row, stages = source(data, b)
    marks = [stages[int(i)-1] for i in xy]
    if k:
        check(b == 107 and 0 < k <= len(TRADES), 'bad trade')
        row = replace(row, marks, TRADES[:k])
    marked_tips(row, marks)
    junction, earned = simplify(row, marks)
    weights = tuple(map(int, weight))
    check(len(weights) == len(marks) and min(weights), 'invalid price')
    n, pivot, _ = junction
    if len(marks) == 2:
        labels, grants = encode(junction, [m['mark'][1:] for m in marks])
        raw = text(labels, grants, *weights, h, len(row['probes']), True, mib=mib)
    else:
        def code(j):
            a, z, t = [local(*m['mark'][1:], j) for m in marks]
            flip = lambda u: u if u == 3 else 3-u
            if (b, xy) == (107, '124'):
                return triple.PALETTE.index((a,z,t))
            if (b, xy) == (3, '347'):
                return triple.PALETTE.index((flip(z), flip(a), t))
            if (b, xy) == (3, '124'):
                return triple.PALETTE.index((flip(z), a, t))
            raise ValueError('unsupported chain')
        labels = [code(j) for j in range(n+1)]
        labels[pivot], labels[n] = labels[n], labels[pivot]
        _, grants = encode(junction, None)
        if b == 3:
            weights = weights[1], weights[0], weights[2]
        raw = triple.text(labels, grants, weights,
                          h, len(row['probes']), mib=mib)
    return raw, earned, len(grants), labels, marks


def direction(tool, raw):
    p = subprocess.run([tool, '--directional'], input=raw, capture_output=True, text=True)
    check(p.returncode == 0, 'directional chart failed '+p.stderr)
    metrics = {k: int(v) for k, v in (s.split('=') for s in p.stderr.split())}
    lines = p.stdout.splitlines()
    check(lines[0].split() == ['credit','first','second','third','count'], 'bad heading')
    result = Counter()
    for line in lines[1:]:
        c,i,j,t,v = map(int,line.split())
        check((c,i,j,t) not in result and v > 0, 'malformed directional cell')
        result[c,i,j,t] = v
    return result, metrics


def solve(data, out, build, name, mib=6000):
    raw, earned, size, _, _ = request(data, name, mib)
    print(name, 'eliminated', earned, 'cuts', size, flush=True)
    if len(earned) == 2:
        counts, work = invoke(build/'test_topology_family_joint_prices', raw, forced=True)
    else:
        c, work = direction(build/'test_topology_family_joint_chain', raw)
        counts = {(u,i,j,l): v for (u,j,i,l),v in c.items()} if name.startswith('3-') else c
    result = Counter()
    for (c,i,j,t), value in counts.items():
        delta = sum(m for w,m in zip((i,j,t), earned) if w == 1)
        result[c+delta, i, j, t] += value
    hist = [[*key, v] for key, v in sorted(result.items())]
    print(name, work, flush=True)
    (out/f'{name}.json').write_text(json.dumps(hist)+'\n')


if __name__ == '__main__':
    import sys
    for case in sys.argv[5:]:
        solve(*map(Path, sys.argv[1:4]), case, int(sys.argv[4]))
