"""Audit conditional branch-for-score transfers and assemble d2's 97-box cover."""
from collections import Counter
import json
from math import prod
from pathlib import Path
import sys

from a15_d2_report import table
from a18_d2 import trees
from a20_d2_once import setup
from a21_joint_profiles import local
from a23_joint_mixed import job, check, marked_tips, geometry
from a23_joint_report import PUB, PLAN, prior, records, best, run
from a23_joint_prices import free
from a24_d2 import PALETTE
from a24_d2_verify import credits, one_each, packed
from a24_joint_chain import parameters
from a24_joint_cover import enhance
from a24_joint_exchange import TRADES, SECOND, replace
from a24_joint_witness import projected, witness

FRESH = {
    91: PLAN[91]+' 23-4-m',
    108: '00-0-m 13-2-mr13 15-2-mr15 23-1-m 25-2-m 35-2-m 45-2-m',
    128: '00-0-m 12-2-m 35-2-m',
    129: '00-0-m 12-2-m 35-2-m',
    9: '00-0-m 12-2-mr12',
    78: '00-0-m 12-2-m 35-2-m',
    76: '00-0-m 12-2-mr12 45-2-m'
}
A23 = PUB/'A23-B23'
FOCUS = {107, 108, 128, 3, 129}


def panel():
    result = prior()
    for r in records(A23/'joint-upper.tsv'):
        if r['box'].isdigit():
            result[int(r['box'])] = int(r['best'])
        elif r['box'] == 'all':
            check(sum(result.values()) == int(r['best']), 'A23 total mismatch')
    check(len(result) == 97 and 99 in result, 'missing box')
    return result


def exchange(before, banks, target):
    """Cover an interval of OLD slacks using a measured NEW price histogram.

    Credits can move in either direction. A tree in [a,b] has a new slack u
    in [a-K,b+K], with price at most min(u,b). Optimize the partition into
    disjoint old intervals. New observations may overlap harmlessly.
    """
    dp = [(0, ())]
    for b in range(len(before)):
        cost, terms = dp[b]
        choices = [(cost+before[b], terms+((b, b, 0, before[b]),))]
        for k, bank in banks.items():
            cap = max(h for h, values in bank)
            if b > cap:
                continue
            for a in range(b+1):
                mass = 0
                for u in range(max(0, a-k), b+k+1):
                    h = min(u, b)
                    mass += min(sum(values[target+u, p] for p in range(h+1))
                                for budget, values in bank if budget >= h)
                cost, terms = dp[a]
                choices.append((cost+mass, terms+((a, b, k, mass),)))
        dp.append(min(choices))
    return dp[-1]


def verify_exchange(before, banks, target, result):
    total, terms = result
    expected = pos = 0
    for a, b, k, value in terms:
        check(pos == a and a <= b < len(before), 'hole in old partition')
        pos = b+1
        if not k:
            check(value == sum(before[a:b+1]), 'wrong old contribution')
        else:
            amount = 0
            for c in range(max(target, a+target-k), b+target+k+1):
                allowed = min(c-target, b)
                eligible = [sum(v for (u, p), v in masses.items() if u == c and p <= allowed)
                            for cap, masses in banks[k] if cap >= allowed]
                check(eligible, 'missing price tail')
                amount += min(eligible)
            check(value == amount, 'wrong transfer')
        expected += value
    check(pos == len(before) and expected == total, 'wrong objective')


def inputs(data, box, k, xy):
    if box == 3:
        check(k in (0, 2), 'bad transfers')
        row, owner, marks, weights = parameters(data, k, xy)
    else:
        check(box == 107 and 0 <= k <= len(TRADES), 'bad trade count')
        row, groups = projected(data)
        # The inherited pair can be compared bin by bin after either binary
        # color class is reversed. Any additional release would break this.
        _, old = job(data, 107, 'r12')
        for x, y in zip(groups[:2], old[:2]):
            check(x['remove'] == y['remove'] and x['mark'][0] == y['mark'][0] and
                  set(x['mark'][1:]) == set(y['mark'][1:]), 'inconsistent inherited pair')
        marks = [groups[i] for i in (0, 1, 3)]
        owner, weights = marks[0]['mark'][0], (1, 1, 4)
        if k:
            row = replace(row, marks, TRADES[:k])
    check(geometry(row, marks) > 0, 'no mark incidence')
    marked_tips(row, marks)
    check(tuple(len(t['remove']) for t in marks) == weights, 'wrong weights')
    check(owner in setup(row), 'missing owner')
    n = len(dict(row['parts'])[owner])
    total = row['factor']*prod(trees(len(children)) for part, children in row['parts'])
    scale, rem = divmod(total, trees(n))
    check(not rem, 'nonuniform owner')
    return row, n, marks, scale


def charts(data, out, b, audit):
    old = data/'larch3-A23-B23.7YViPMG3/joint'
    jobs = [(f, f.stem.split('-')[1:]) for f in sorted(out.glob(f'{b}-*.json'))]
    if b == 107:
        jobs.insert(0, (old/'107-12-2-r12.json', ['12', '2', '0']))
    else:
        jobs.insert(0, (old/'3-12-0-m.json', ['12', '0', '0']))
    price, cells, proof, ones = {}, {}, {}, {}
    for path, code in jobs:
        xy, h = code[0], int(code[1])
        k = int(code[2]) if len(code) > 2 else 0
        check(xy in ('12', '124', '347') and h >= 0, 'unrecognized chart')
        if xy == '347':
            check(b == 3 and k == 0 and h in (0,1), 'unsupported auxiliary')
            row, n, marks, scale = inputs(data, b, k, xy)
            counts = packed(path)
            check(all(0 <= c <= len(row['probes']) and min(i,j,t)>=1 and max(j,t)<=2 and i<=2+h
                      for c,i,j,t in counts), 'unsupported complement')
            labels = []
            for j in range(n+1):
                a, y, d = [local(*m['mark'][1:], j) for m in marks]
                labels.append(PALETTE.index((3 if y == 3 else 3-y, 3 if a == 3 else 3-a, d)))
            check(sum(v for (c,i,j,t),v in counts.items() if i == j == t == 1) ==
                  one_each(n, labels)*scale, 'wrong auxiliary intersection')
            reference = packed(old/'3-34-2-m.json')
            marginal = Counter()
            costs = Counter()
            for (c,i,j,t),v in counts.items():
                p = max(0, i-2)
                marginal[c,min(i, 2),j,p] += v
                costs[c,p] += v
            if h:
                check(Counter({q: v for q, v in counts.items() if q[1] <= 2}) ==
                      packed(out/'3-347-0-0.json'), 'auxiliary overlap')
            check(not (marginal-reference), 'auxiliary exceeds projected pair')
            price[k, xy, h] = costs
            audit.append((b, path.stem, k, xy, h, len(counts),
                          len({t[1:] for t in counts}), sum(counts.values())))
            continue
        if k not in proof:
            proof[k] = inputs(data, b, k, '124')
        row, n, marks, scale = proof[k]
        triple = xy == '124'
        counts = packed(path)
        raw, marginal, costs = Counter(), Counter(), Counter()
        for (c, i, j, t), mass in counts.items():
            p = (max(0, i-2)+max(0, j-2)+len(marks[2]['remove'])*max(0, t-2)
                 if triple else t)
            check(0 <= c <= len(row['probes']) and 0 <= p <= h and min(i, j) >= 1
                  and (t >= 1 if triple else max(i, j) <= 2), 'bad price bin')
            raw[i, j, t] += mass
            costs[c, p] += mass
            if triple:
                marginal[c, min(i, 2), min(j, 2), max(0, i-2)+max(0, j-2)] += mass
        if triple:
            def code_at(j):
                a, y, d = [local(*t['mark'][1:], j) for t in marks]
                return (3 if y == 3 else 3-y, a, d) if b == 3 else (a, y, d)
            labels = [PALETTE.index(code_at(j)) for j in range(n+1)]
            check(raw[1, 1, 1] == one_each(n, labels)*scale, 'wrong score-one overlap')
            if b == 107:
                if k not in ones:
                    ones[k] = credits(row, labels, marks[0]['mark'][0])
                check(Counter({c: v for (c,i,j,t), v in counts.items() if i == j == t == 1})
                      == ones[k], 'wrong credit-conditioned overlap')
            for (terms, name, cap), pair in cells.items():
                if terms == k and name == '12':
                    check(all(m <= pair[q] for q, m in marginal.items() if q[-1] <= cap),
                          'projected pair exceeded')
        else:
            expected = free(n, [q['mark'][1:] for q in marks[:2]], (1, 1), 2+h, 2+h, h, True)
            check(raw == Counter({q: v*scale for q, v in expected.items()}), 'wrong pair totals')
        for (terms, name, cap), other in cells.items():
            if name != xy:
                continue
            limit = min(cap, h)
            def restrict(hist):
                vals = Counter()
                for (u, i, j, d), v in hist.items():
                    p = (max(0, i-2)+max(0, j-2)+len(marks[2]['remove'])*max(0, d-2)
                         if triple else d)
                    if p <= limit:
                        vals[(u if k == terms else 0), i, j, d] += v
                return vals
            check(restrict(other) == restrict(counts), 'unequal chart overlap')
        check((k, xy, h) not in cells, 'duplicate chart')
        cells[k, xy, h] = counts
        price[k, xy, h] = costs
        audit.append((b, path.stem, k, xy, h, len(counts), len(raw), sum(costs.values())))
    target = proof[0][0]['target']
    check(all(r['target'] == target for r, *_ in proof.values()), 'modified target')
    return target, price, cells


def bands(before, cells, target, weight, b, ledger):
    # For old slack s < weight, every feasible fourth score is <= 2.
    # A common exact pair price p, i,j bin can be measured by ANY chart
    # covering p, regardless of how the credits have shifted.
    limit = min(weight-1, max(cap for k, name, cap in cells))
    candidates = []
    for end in range(limit+1):
        rows = []
        for p in range(end+1):
            for i in (1, 2):
                for j in (1, 2):
                    if p and i == j == 1:
                        continue
                    bounds = []
                    for (k, name, cap), raw in cells.items():
                        if cap < p:
                            continue
                        value = 0
                        for (c, a, d, z), v in raw.items():
                            if not target+p <= c <= target+end+k:
                                continue
                            if name == '124' and z > 2:
                                continue
                            t = max(0, a-2)+max(0, d-2) if name == '124' else z
                            if (min(a, 2), min(d, 2), t) == (i, j, p):
                                value += v
                        bounds.append((value, k, name, cap))
                    value, k, name, cap = min(bounds)
                    rows.append((b, end, p, i, j, k, name, cap, value))
        prefix = sum(r[-1] for r in rows)
        suffix = sum(before[end+1:])
        candidates.append((prefix+suffix, end, rows))
        ledger['prefix'].append((b, end, prefix, suffix, prefix+suffix))
    total, end, selected = min(candidates)
    ledger['bands'].extend(selected)
    return total


def special(data, out, b, expected, ledger):
    target, grid, cells = charts(data, out, b, ledger['checks'])
    if b == 107:
        before = [int(r['best']) for r in records(A23/'joint-credits.tsv') if r['box'] == '107']
        individual = json.loads((data/'larch3-A23-B23.7YViPMG3/joint/107-scalar.json').read_text())
        extra = Counter()
        for c, i, v in individual[2]:
            if i <= 4:
                extra[c, max(0, i-2)] += v
    else:
        before = [int(r['tariff']) for r in records(A23/'joint-mixed.tsv')
                  if r['box'] == '3' and r['mode'] == 'm']
    check(sum(before) == expected, 'wrong original ledger')
    coupled = []
    for s, base in enumerate(before):
        c = target+s
        quotes = {}
        for (k, name, h), costs in grid.items():
            if k or name != '124':
                continue
            if name not in quotes or len(quotes[name]) < h+1:
                quotes[name] = [costs[c, p] for p in range(h+1)]
        if b == 107:
            quotes['3'] = [extra[c, p] for p in range(3)]
        bound, receipt = best(quotes, s, base)
        coupled.append(bound)
        ledger['slices'].append((b, c, base, bound, receipt))
    banks = {}
    for (k, name, h), costs in grid.items():
        if k:
            banks.setdefault(k, []).append((h, costs))
    for k, bank in banks.items():
        for u in range(max(h for h, values in bank)+k+1):
            c = target+u
            for (terms, name, h), costs in grid.items():
                if terms == k:
                    ledger['transfers'].append((b, k, name, h, c, *[costs[c, p] if p <= h else '-'
                                                                   for p in range(4)]))
    simple = sum(coupled)
    if b == 3:
        coupled = enhance(data, target, grid, coupled, ledger['tuples'])
    changed = exchange(before, banks, target)
    joint = exchange(coupled, banks, target)
    for policy, source, result in [('exchange', before, changed), ('joint', coupled, joint)]:
        verify_exchange(source, banks, target, result)
        for a, z, k, v in result[1]:
            ledger['cover'].append((b, policy, a, z, k, v))
    check(joint[0] <= min(sum(coupled), changed[0]) <= expected, 'nonmonotone result')
    routed = bands(coupled, cells, target, 4 if b == 107 else 2, b, ledger)
    return expected, simple, changed[0], joint[0], min(joint[0], routed)


def report(data, out):
    original = panel()
    new = {}
    ledger = {k: [] for k in ('checks', 'slices', 'transfers', 'cover', 'bands', 'prefix', 'tuples')}
    for b in (107, 3):
        new[b] = special(data, out, b, original[b], ledger)
        print('coupled', b, *('%.8g'%v for v in new[b]), flush=True)
    mixed = {k: [] for k in ('credits', 'charts', 'shift', 'mixed', 'tails')}
    for b, plan in FRESH.items():
        previous = PLAN.get(b)
        PLAN[b] = plan
        try:
            totals, selected = run(data, out, b, mixed)
        finally:
            del PLAN[b]
            if previous:
                PLAN[b] = previous
        check(selected == 'm', 'unexpected mixed ledger')
        base, result = min(original[b], totals[0]), min(original[b], totals[-1])
        new[b] = (result, result, result, result, result)
        print('mixed', b, '%.8g %.8g'%(base, result), flush=True)
    rows = []
    for b, values in new.items():
        rows.append((b, original[b], *values))
    for name, subset in [('requested', FOCUS), ('all', set(new))]:
        rest = sum(n for b, n in original.items() if b not in subset)
        totals = [rest+sum(r[q] for r in rows if r[0] in subset) for q in range(1, 7)]
        check(totals[0] == sum(original.values()), 'incomplete cover')
        rows.append((name, *totals))
        print(name, totals[-1], 'factor', totals[0]/totals[-1], flush=True)
    table(out/'d2-joint-upper.tsv', 'box A23 pairs coupled exchange intervals best', rows)
    for key, fields in [('tuples', 'credit vectors before after offers'),
                        ('bands', 'box last_slack price i j trades marks budget upper'),
                        ('prefix', 'box last_slack prefix suffix total'),
                        ('checks', 'box job trades marks budget cells projections mass'),
                        ('slices', 'box credit A23 coupled receipt'),
                        ('transfers', 'box trades marks budget credit p0 p1 p2 p3'),
                        ('cover', 'box policy first_slack last_slack trades upper')]:
        table(out/f'd2-joint-{key}.tsv', fields, ledger[key])
    table(out/'d2-joint-pairs.tsv', 'box job target pair paid cells projection', mixed['charts'])
    table(out/'d2-joint-mixed.tsv', 'box mode credit slack tariff receipt', mixed['mixed'])
    table(out/'d2-joint-tails.tsv', 'box mode extra cut original shifted prefix suffix total', mixed['tails'])
    witness(data, out)


if __name__ == '__main__':
    report(*map(Path, sys.argv[1:]))
