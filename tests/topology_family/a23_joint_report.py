#!/usr/bin/env python3
"""Verify d2 weighted price charts and prove the assembled supplemental upper bound."""
import argparse
from collections import Counter
import json
from pathlib import Path
from a15_d2_report import table
from a18_d2 import trees
from a22_joint_report import PUB, previous, records, scalar
from a23_joint_mixed import job
from a23_joint_prices import compact, free, pay, price, recover, splice, tighten, transport
from optimal import check

PLAN = {
    89: '1244 3443 12-3 34-3',
    18: '1244 3443 12-3 34-3',
    5: '1244 3534 12-3 35-3 12-4 00-0-m 12-3-m 35-3-m 67-2-mx574_337',
    107: '2442 24-3 15-2-e1057 12-2-r12 14-2-r14',
    96: '1442 14-3 25-2-e1057',
    3: '12-4 34-4 00-0-m 12-0-m 34-2-m 67-1-mx218_1167 12-3-m1135 34-3-m1135 67-2-m1135x218_1167 12-2-m1135_655',
    100: '1343 23-3 14-3 25-2-e1057',
    99: '1343 13-3 24-2-e1057',
    41: '1233 3433 12-2',
    39: '1233 3433 12-2',
    16: '1233 3433 12-2',
    14: '1233 3433 12-2',
    111: '15-2 25-2 00-0-m 15-3-m 36-2-mx1171',
    43: '12-2 34-2',
    10: '12-2 35-2',
    110: '23-2 13-2-r13',
    91: '00-0-m 13-2-mr13 23-1-m 14-1-mr14 13-2-r13 14-2-r14',
    52: '00-0-m 12-1-m 12-2-m 35-1-mx574',
    53: '00-0-m 12-1-m 12-2-m 35-1-mx574'
}
FOCUS = {89, 18, 5, 107, 96}
A22 = PUB/'A22-B22'


def prior():
    panel = previous()
    before = {r['box']: int(r['best']) for r in records(A22/'joint-upper.tsv')}
    for k, v in before.items():
        if k.isdigit():
            panel[int(k)] = v
    check(sum(panel.values()) == before['all'] and len(panel) == 97 and 99 in panel,
          'A22 cover changed')
    return panel


def read_chart(path, row, stages, total, scalar_bins, mixed, projected=False):
    """Check all price totals by an independent unconditioned generating function."""
    code = path.stem.split('-')[1:]
    pair = code[0][:2]
    x, y = map(int, pair)
    check(0 < x < y <= len(stages), 'invalid pair indices')
    left, right = stages[x-1], stages[y-1]
    owner, l, r = left['mark']
    other, q, z = right['mark']
    n = len(dict(row['parts'])[owner])
    weights = len(left['remove']), len(right['remove'])
    check(owner == other and min(weights) >= 1, 'incompatible owners')
    a, b = weights
    clipped = len(code) > 1
    if clipped:
        budget = cap = int(code[1])
        hi, hj = 2+budget//a, 2+budget//b
    else:
        hi, hj = map(int, code[0][2:])
        budget = pay(a, b, hi, hj)
        cap = min(a*(hi-1), b*(hj-1))-1
    scale, rem = divmod(total, trees(n))
    check(not rem and cap >= 0, 'nonuniform projection')
    raw = json.loads(path.read_text())
    seen, costs, summary = set(), Counter(), Counter()
    marginal = [Counter(), Counter()]
    observed = Counter()
    for item in raw:
        if clipped:
            c, i, j, p, v = item
        else:
            c, i, j, v = item
            p = pay(a, b, i, j)
        check((c, i, j, p) not in seen and v > 0 and 0 <= c <= len(row['probes']) and
              1 <= i <= (2 if clipped else hi) and 1 <= j <= (2 if clipped else hj) and
              0 <= p <= budget, 'invalid chart cell')
        seen.add((c, i, j, p))
        summary[i, j, p] += v
        marginal[0][c, min(2, i)] += v
        marginal[1][c, min(2, j)] += v
        if p <= cap:
            costs[c, p] += v
            observed[c, min(2, i), min(2, j), p] += v
    expected = free(n, ((l, r), (q, z)), weights, hi, hj, budget, clipped)
    check(summary == Counter({k: v*scale for k, v in expected.items()}), 'projection error')
    if not mixed:
        for i, index in enumerate((x-1, y-1)):
            if index < len(scalar_bins):
                if projected:
                    # Releasing an anchor can change a two into a one.
                    for (c, score), v in marginal[i].items():
                        available = sum(scalar_bins[index][c, s] for s in range(score, 3))
                        check(v <= available, 'projected marginal exceeded')
                else:
                    check(not (marginal[i]-scalar_bins[index]), 'marginal exceeded')
    return pair, cap, costs, observed, len(raw), len(summary)


def histogram(masses, n, c):
    return [masses[c, p] for p in range(n+1)]


def confirm_overlap(a, b):
    cap = min(a[0], b[0])
    def select(record):
        return {k: v for k, v in record[2].items() if k[-1] <= cap}
    check(select(a) == select(b), 'unequal histogram overlap')


def best(tables, s, population, d=3):
    receipt = price(tables, s, d)
    if receipt is None or population <= receipt[0]:
        return population, 'volume'
    return receipt[0], compact(receipt)


def run(data, out, box, ledgers):
    row, stages = job(data, box, '')
    tabs, volume, total = scalar(data, out, box, row, stages)
    scalar_bins, solo = [], {}
    for j, (tab, stage) in enumerate(zip(tabs, stages), 1):
        m = len(stage['remove'])
        bins, values = Counter(), Counter()
        for (c, i), v in tab.items():
            bins[c, min(2, i)] += v
            values[c, m*max(0, i-2)] += v
        scalar_bins.append(bins)
        # Exact bins through score four. Scores >=5 enter only the fallback volume.
        solo[str(j)] = (3*m-1, values)
    ordinary, clipped, extended = {}, {}, {}
    alternatives, populations = {}, {}
    identities = {}
    parameters = {'': (row, stages)}
    for code in PLAN[box].split():
        path = out/f'{box}-{code}.json'
        chunks = code.split('-')
        mode = chunks[2] if len(chunks) == 3 else ''
        if mode not in parameters:
            parameters[mode] = job(data, box, mode)
        new, groups = parameters[mode]
        mixed = mode.startswith('m')
        if chunks[0] == '00':
            raw = json.loads(path.read_text())
            pop = Counter({c: value for c, i, j, p, value in raw})
            check(mixed and len(raw) == len(pop) and sum(pop.values()) == total and
                  all(i == j == p == 0 and value > 0 and 0 <= c <= len(new['probes'])
                      for c, i, j, p, value in raw), 'invalid mixed volume')
            populations[mode] = pop
            ledgers['charts'].append((box, code, new['target'], '00', 0, len(raw), 1))
            continue
        pair, cap, costs, observed, cells, bins = read_chart(
            path, new, groups, total, scalar_bins, mixed, mode.startswith('r'))
        ledgers['charts'].append((box, code, new['target'], pair, cap, cells, bins))
        if mixed:
            root_mode = mode.split('x')[0].split('r')[0]
            check(new == parameters[root_mode][0], 'mixed cohort changed')
            for i in map(int, pair):
                assignment = groups[i-1]
                for other, (prior_row, prior_groups) in parameters.items():
                    if other.split('x')[0].split('r')[0] == root_mode and i <= len(prior_groups):
                        check(assignment['remove'] == prior_groups[i-1]['remove'], 'inconsistent extra mark')
            bank = alternatives.setdefault(root_mode, {})
        else:
            bank = extended
        signature = tuple((groups[int(j)-1]['remove'], groups[int(j)-1]['mark']) for j in pair)
        check(identities.setdefault(pair, signature) == signature, 'different pair definitions')
        entry = cap, costs, observed
        if pair in bank:
            confirm_overlap(bank[pair], entry)
        if pair not in bank or cap > bank[pair][0]:
            bank[pair] = entry
        if not mode:
            dest = ordinary if len(chunks) == 1 else clipped
            if pair not in dest or cap > dest[pair][0]:
                dest[pair] = entry
    controls = {}
    if box == 3:
        controls = {int(r['credit']): int(r['projected']) for r in records(A22/'joint-credits.tsv')
                    if int(r['box']) == 3}
        check(sum(controls.values()) == prior()[3], 'A22 slice mismatch')
    direct, rectangles, compressed, expanded, paid = [], [], [], [], []
    check(row['target'] > 0, 'credit target truncated')
    for s in range(max(volume)-row['target']+1):
        c = s+row['target']
        base = {k: histogram(v, n, c) for k, (n, v) in solo.items()}
        def arm(bank, d=1):
            pairs = {k: histogram(v, n, c) for k, (n, v, _) in bank.items()}
            return best({**base, **pairs}, s, volume[c], d)
        u, _ = arm({})
        v, _ = arm(ordinary)
        w, _ = arm(clipped)
        z, _ = arm(extended)
        y, receipt = arm(extended, 3)
        check(0 <= y <= z <= min(v, w) <= max(v, w) <= u <= volume[c], 'nonmonotone tariff')
        direct.append(u)
        rectangles.append(v)
        compressed.append(w)
        expanded.append(z)
        paid.append(min(y, controls.get(c, y)))
        ledgers['credits'].append((box, c, volume[c], u, v, w, z, y, receipt, paid[-1]))
    # At exactly one extra grant a discrete difference recovers the event at
    # every old credit and price. Exclude that site from all other charges.
    before_shift = sum(paid)
    for mode, bank in alternatives.items():
        new, groups = parameters[mode]
        if new['target']-row['target'] != 1:
            continue
        conditional = {}
        for pair in sorted(extended.keys() & bank.keys()):
            n = min(bank[pair][0], extended[pair][0])
            components = recover(extended[pair][1], bank[pair][1], len(row['probes']), n)
            conditional[pair] = n, components
        for s in range(len(paid)):
            c = s+row['target']
            subtotal = 0
            for event in (0, 1):
                slack = s-1+event
                if slack < 0:
                    continue
                tables = {k: histogram(v, n, c) for k, (n, v, *_) in {**solo, **extended}.items()
                          if all(int(j) <= len(stages) and stages[int(j)-1] == groups[int(j)-1]
                                 for j in k)}
                tighten(tables, {k: histogram(parts[event], n, c)
                                 for k, (n, parts) in conditional.items()})
                quote, receipt = best(tables, slack, volume[c])
                subtotal += quote
                ledgers['shift'].append((box, mode, c, event, slack, quote, receipt))
            paid[s] = min(paid[s], subtotal)

    winner, selected = sum(paid), '-'
    for mode, bank in alternatives.items():
        new, groups = parameters[mode]
        offset = new['target']-row['target']
        activated = {s for (s, masks, old), (_, _, cuts) in zip(row['probes'], new['probes'])
                     if cuts != old}
        check(len(activated) == offset, 'incorrect new credit count')
        check(offset > 0, 'missing mixed occurrences')
        receipts = {}
        for s in range(len(paid)):
            c = s+new['target']
            tables = {k: histogram(v, n, c) for k, (n, v, _) in bank.items()}
            previous = {k: t for k, t in {**solo, **extended}.items()
                        if all(int(j) <= len(stages) and stages[int(j)-1] == groups[int(j)-1]
                               for j in k)}
            tighten(tables, transport(previous, c, offset))
            if mode == 'm':
                for other, observed in alternatives.items():
                    if other != mode:
                        old, old_groups = parameters[other]
                        check(all(set(x[2]) <= set(y[2]) for x, y in zip(old['probes'], new['probes'])),
                              'non-nested credits')
                        overlap = {k: t for k, t in observed.items()
                                   if all(int(j) <= len(stages) and old_groups[int(j)-1] ==
                                          groups[int(j)-1] for j in k)}
                        tighten(tables, transport(overlap, c, new['target']-old['target']))
            cap = (populations[mode][c] if mode in populations else
                   sum(volume[j] for j in range(c-offset, c+1)))
            quote, receipt = best(tables, s, cap)
            receipts[s] = quote
            ledgers['mixed'].append((box, mode, c, s, quote, receipt))
        value, cut = splice(paid, receipts)
        ledgers['tails'].append((box, mode, offset, cut, before_shift, sum(paid),
                                 sum(receipts[i] for i in range(cut)), sum(paid[cut:]), value))
        if value < winner:
            winner, selected = value, mode
    return [sum(r) for r in (direct, rectangles, compressed, expanded, paid)] + [winner], selected


def report(data, out):
    panel = prior()
    tables = {'charts': [], 'credits': [], 'mixed': [], 'tails': [], 'shift': []}
    cover = []
    for b in PLAN:
        sums, name = run(data, out, b, tables)
        cover.append([b, panel[b], *sums, min(panel[b], sums[-1]), name])
        print('box', b, *('%.7g' % v for v in cover[-1][1:-1]), name, flush=True)
    for label, subset in [('requested', FOCUS), ('all', set(PLAN))]:
        rest = sum(v for k, v in panel.items() if k not in subset)
        sums = [rest+sum(min(r[1], r[k]) for r in cover if r[0] in subset) for k in range(1, 9)]
        cover.append([label, *sums, '-'])
        print(label, sums[-1], flush=True)
    table(out/'joint-upper.tsv', 'box A22 solo rectangle clipped extended tariffs refined best mode', cover)
    for key, header in [('charts', 'box job target pair paid cells projection'),
                        ('credits', 'box credit volume solo rectangle clipped extended tariff receipt best'),
                        ('mixed', 'box mode credit slack tariff receipt'),
                        ('shift', 'box mode credit event slack tariff receipt'),
                        ('tails', 'box mode extra cut original shifted prefix suffix total')]:
        table(out/f'joint-{key}.tsv', header, tables[key])


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('data', type=Path)
    parser.add_argument('out', type=Path)
    args = parser.parse_args()
    report(args.data, args.out)
