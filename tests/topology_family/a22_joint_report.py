#!/usr/bin/env python3
"""Verify score charts, solve the score-tuple relaxations and assemble all d2 boxes."""
import argparse
from collections import Counter
import csv
from itertools import product
import json
from math import prod
from pathlib import Path

from a15_d2_report import table
from a18_d2 import histogram, trees
from a21_joint import joint
from a21_joint_report import thresholds
from a22_joint_prices import model, price, verify
from a22_joint_run import BOXES, check, load

PUB = Path(__file__).resolve().parents[2]/'publication'
A21 = 'larch3-A21-B21.zMYXFzug/joint'
PLAN = {53: ['1243', '1224'], 52: ['1243', '1224'], 91: ['2343', '2352'],
        3: ['1252', '1225', '1234', '3432', '1262', '1244', '1253'], 97: [], 43: [], 111: []}


def records(file):
    with file.open() as stream:
        return list(csv.DictReader(stream, delimiter='\t'))


def previous():
    panel = {int(r['box']): int(r['upper']) for r in records(PUB/'A20-B20/d2-cover.tsv')}
    before = {r['box']: int(r['best']) for r in records(PUB/'A21-B21/joint-upper.tsv')}
    for b in (3, 5):
        panel[b] = before[str(b)]
    check(len(panel) == 97 and 99 in panel and sum(panel.values()) == before['all97'],
          'A21 cover mismatch')
    return panel


def scalar(data, out, b, row, stages):
    src = data/A21 if b == 3 else out
    tabs = json.loads((src/f'{b}-scalar.json').read_text())
    check(len(tabs) == len(stages), 'missing marginal')
    original = row['factor']*prod(trees(len(ch)) for part, ch in row['parts'])
    marks = []
    volume = None
    for stage, raw in zip(stages, tabs):
        _, x, y = stage['mark']
        a, t = x.bit_count(), y.bit_count()
        scale, rem = divmod(original, trees(a+t-1))
        check(not rem, 'nonuniform marginal')
        weights = Counter({(c, i): v for c, i, v in raw})
        check(len(weights) == len(raw) and all(0 <= c <= len(row['probes']) and
              1 <= i <= 5 and v > 0 for (c, i), v in weights.items()), 'invalid scalar input')
        total, by_score = Counter(), Counter()
        for (c, i), v in weights.items():
            total[c] += v
            by_score[i] += v
        check(all(scale*histogram(a, t, i) == by_score[i] for i in range(1, 5)),
              'wrong unconditional score')
        check(sum(total.values()) == original and (volume is None or total == volume),
              'different credit populations')
        volume = total
        marks.append(weights)
    return marks, volume, original


def rectangle(file, row, stages, marks, volume, original, code, cap, relaxed=False):
    """Check all projections, both margins and the credit-free score histogram."""
    x, y, h, k = map(int, code)
    owner, l, r = stages[x-1]['mark']
    other, p, q = stages[y-1]['mark']
    check(owner == other and 1 <= x < y <= len(stages), 'inconsistent owner')
    n = len(dict(row['parts'])[owner])
    # Discard all event corrections and use the original exterior.
    exact, _ = joint((n, n, {}), ((l, r), (p, q)), 0, h, k)
    factor, rem = divmod(original, trees(n))
    check(not rem, 'nonuniform joint projection')
    raw = json.loads(file.read_text())
    values = Counter({(c, i, j): v for c, i, j, v in raw})
    check(len(values) == len(raw) and all(0 <= c <= cap and 1 <= i <= h and 1 <= j <= k and v >= 0
          for (c, i, j), v in values.items()), 'invalid joint cell')
    for i, j in product(range(1, h+1), range(1, k+1)):
        check(sum(values[c, i, j] for c in range(cap+1)) == factor*exact[0, i, j],
              'wrong joint unconditional count')
    for axis, index in enumerate((x-1, y-1), 1):
        left = Counter()
        for (c, i), v in marks[index].items():
            left[min(c, cap), i] += v
        if axis == 2 and relaxed:
            # One uncertain terminal can reduce a score by at most one.
            for c in volume:
                for s in range(1, k+1):
                    selected = sum(values[c, i, s] for i in range(1, h+1))
                    check(selected <= left[c, s]+left[c, s+1], "projected marginal violation")
        else:
            for key, v in values.items():
                left[key[0], min(key[axis], 5)] -= v
            check(min(left.values()) >= 0, 'pair exceeds marginal')
    # Completeness holds on the whole score rectangle, including absent cells.
    return (x-1, y-1), {
        c: {(i, j): values[c, i, j] for i, j in product(range(1, h+1), range(1, k+1))}
        for c in volume if c < cap or max(volume) <= cap
    }


def merge(target, other):
    for c, cells in other.items():
        dest = target.setdefault(c, {})
        for key, value in cells.items():
            check(dest.setdefault(key, value) == value, 'different overlap count')


def charts(data, out, b, row, stages, marks, volume, total, codes):
    old, full = {}, {}
    if b == 3:
        for i, j in ((3, 3), (4, 3), (2, 4)):
            key, local = rectangle(data/A21/f'3-{i}-{j}.json', row, stages, marks, volume, total,
                                   f'12{i}{j}', row['target']+6)
            merge(old.setdefault(key, {}), local)
    for code in codes:
        key, local = rectangle(out/f'{b}-{code}.json', row, stages, marks, volume, total,
                               code, len(row['probes']))
        if b == 3 and code in ('3432', '1262', '1244', '1253'):
            local = {c: cells for c, cells in local.items() if c <= 22}
        merge(full.setdefault(key, {}), local)
    for key, values in old.items():
        merge(full.setdefault(key, {}), values)
    return old, full


def encode(values):
    return ';'.join(','.join(map(str, k))+'='+str(v) for k, v in sorted(values.items())) or '-'


def decode(text):
    if text == '-':
        return {}
    raw = [v.split('=') for v in text.split(';')]
    result = {tuple(map(int, key.split(','))): int(v) for key, v in raw}
    check(len(result) == len(raw), 'duplicate receipt term')
    return result


class Ledger:
    def __init__(self, source, memo):
        self.items = []
        self.pending = None
        self.allow_new = source is None
        if source or memo:
            terms = records(source/'joint-prices.tsv' if source else memo)
            self.pending = {(int(r['box']), int(r['credit']), r['arm']): r for r in terms}
            check(len(self.pending) == len(terms), 'duplicate price receipt')

    def solve(self, b, credit, arm, rows, known, sizes, slack):
        if self.pending is None or (self.allow_new and (b, credit, arm) not in self.pending):
            value, (den, dual, primal), _ = price(rows, known, sizes, slack)
        else:
            r = self.pending.pop((b, credit, arm))
            den = int(r['denominator'])
            dual, primal = decode(r['dual']), decode(r['primal'])
            value = verify(*model(rows, known), sizes, slack, den, dual, primal)
            check(int(r['upper']) == value, 'wrong price objective')
        self.items.append((b, credit, arm, value, den, encode(dual), encode(primal)))
        return value

    def write(self, out):
        check(not self.pending, 'unused receipts')
        table(out/'joint-prices.tsv', 'box credit arm upper denominator dual primal', self.items)


def totals(b, data, out, ledger, codes):
    row, stages = load(data, b)
    sizes = [len(stage['remove']) for stage in stages]
    marks, volume, total = scalar(data, out, b, row, stages)
    old, full = charts(data, out, b, row, stages, marks, volume, total, codes)
    projected = {}
    if b == 91:
        from a22_joint_trim import project
        check(sizes[0] == 1 and sizes[2] == 4, "projection weights")
        _, projected = rectangle(out/"91-trim52.json", row, project(row, stages), marks,
                                 volume, total, "1352", len(row["probes"]), relaxed=True)
    slices = []
    for c, v in sorted(volume.items()):
        slack = c-row['target']
        if slack < 0:
            continue
        rows = [[tab[c, i] for i in range(1, 6)] for tab in marks]
        # At high slack there are many more affordable profiles than distinct
        # constraints. Compare to the scalar threshold construction throughout.
        costs = [[sum(mass for i, mass in enumerate(r, 1) if m*max(0, i-2) < h)
                  for h in range(slack+2)] for m, r in zip(sizes, rows)]
        direct, _ = thresholds(costs, slack+1)
        scalar_bound = ledger.solve(b, c, 'solo', rows, {}, sizes, slack)
        prev = {k: values[c] for k, values in old.items() if c in values}
        now = {k: values[c] for k, values in full.items() if c in values}
        baseline = (ledger.solve(b, c, 'prior', rows, prev, sizes, slack) if prev else scalar_bound)
        first = {k: cells for k, cells in now.items() if k != (2, 3)}
        strongest = (ledger.solve(b, c, 'joint', rows, now, sizes, slack) if now != prev else baseline)
        single = (ledger.solve(b, c, 'first', rows, first, sizes, slack) if first != now else strongest)
        check(0 <= strongest <= single <= baseline <= scalar_bound <= direct <= v, 'nonmonotone relaxation')
        best = strongest
        if projected and slack <= 3:
            pair_bound = sum(n for (i, j), n in projected[c].items() if i <= 2+slack)
            best = min(strongest, pair_bound)
        slices.append((b, c, v, direct, scalar_bound, baseline, single, strongest, best))
    return slices


def report(data, out, source=None, memo=None):
    ledger = Ledger(source, memo)
    prior = previous()
    cover = []
    parts = []
    for b, codes in PLAN.items():
        slices = totals(b, data, out, ledger, codes)
        parts.extend(slices)
        sums = list(map(sum, zip(*(r[2:] for r in slices))))
        cover.append([b, prior[b], *sums, min(prior[b], sums[-1])])
        print('box', b, 'A21', prior[b], 'new', cover[-1][-1], flush=True)
    ledger.write(out)
    table(out/'joint-credits.tsv', 'box credit population direct scalar prior_joint first_pair joint projected', parts)
    summary = []
    for label, selection in [('requested', {53, 52, 91}), ('next', set(PLAN)-{3}), ('all', set(PLAN))]:
        rest = sum(v for b, v in prior.items() if b not in selection)
        selected = [r for r in cover if r[0] in selection]
        summary.append([label, *[rest+sum(min(r[1], r[k]) for r in selected) for k in range(1, 10)]])
    print("all97", summary[-1][-1], flush=True)
    table(out/'joint-upper.tsv', 'box A21 credit direct scalar prior_joint first_pair joint projected best', cover+summary)


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('data', type=Path)
    p.add_argument('out', type=Path)
    proofs = p.add_mutually_exclusive_group()
    proofs.add_argument('--receipts', type=Path)
    proofs.add_argument('--memo', type=Path, help="recheck existing receipts, solve missing ones")
    args = p.parse_args()
    report(args.data, args.out, args.receipts, args.memo)
