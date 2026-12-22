"""Freeze T20 rankings before opening the held labels.

Run with BLAS threads fixed to one. Model inputs are the three exposed
observation layers, current menus and labelled historical menus only.
"""
import csv
from collections import defaultdict
from hashlib import sha256
import json
from math import log2
from pathlib import Path
from random import Random
import sys

import numpy as np

from optimal import check

TASKS = ('price', 'new')
PRIMARY = ('rank', 'dmd')
CONTROLS = ('direct', 'now', 'live', 'rank', 'frozen', 'reverse', 'unweighted', 'dmd')
NULLS = 31


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter='\t'))


def table(path, fields, rows):
    with path.open('x') as out:
        print(*fields.split(), sep='\t', file=out)
        for row in rows:
            check(len(row) == len(fields.split()), ('width', path, row))
            print(*row, sep='\t', file=out)


def mat(a):
    return np.asarray(a, dtype=float)


def norm(x):
    z = x - x.mean(axis=0)
    return np.clip(z / np.maximum(z.std(axis=0), 1e-6), -3, 3)


def raw_price(r):
    return int(r['base']) - int(r['price']), log2(int(r['count']) / int(r['orig']))


def outcomes(r):
    gain, volume = raw_price(r)
    share = int(r['shared']) / int(r['count'])
    joint = min(int(r['left']), int(r['right'])) - int(r['price'])
    return gain, volume, share, joint


def labels(rows):
    out = []
    for r in rows:
        gain, volume, share, _ = outcomes(r)
        out.append([8 * gain + np.tanh(volume / 3) + .05 * share, int(share > 0)])
    return mat(out)


def fixed_controls(a, b, edge, record):
    base, orig = int(edge['base']), int(edge['orig'])
    gain, volume = raw_price(edge)
    shared = int(edge['shared']) / int(edge['count'])
    costs = [base - int(u['price']) for u in (a, b)]
    vols = [log2(int(u['count']) / orig) for u in (a, b)]
    spans = [int(u['anchor'], 16) for u in (a, b)]
    x, y = spans
    overlap = (x & y).bit_count() / (x | y).bit_count()
    size = int(edge['slots'])
    row = [gain, volume, np.tanh(volume), shared, int(shared > 0), size, gain / size, volume / size,
           min(costs), max(costs), min(vols), max(vols), gain - max(costs), volume - sum(vols),
           overlap, int(x == y), int(bool(x & y and x & ~y and y & ~x))]
    for fn in (lambda r: int(r['slots']), lambda r: log2(int(r['anchor'], 16).bit_count()),
               lambda r: float(r['usage2']), lambda r: log2(1 + int(r['reach2'])),
               lambda r: int(r['slack']), lambda r: record['excess'][int(r['id'])]):
        row += sorted([fn(a), fn(b)])
    i, j = int(edge['a']), int(edge['b'])
    row.extend([record[k][i][j] for k in ('burden', 'palette')])
    return row


def activity(a, b, chart, t):
    # Exclusive events have exact joint price even if none is optimal.
    (base, n, _), left, right, both = chart
    check(base >= 0 and n, 'invalid empty event')
    price, count, width = both
    best = min(p for p, _, _ in chart if p >= 0)
    rival = min(p for p, _, _ in chart[:3] if p >= 0)
    opportunity = sum(c for p, c, _ in chart if p == best)
    reached = int(price >= 0)
    gap = price - best if reached else 8
    excess = rival - price if reached else -8
    payoff = count / opportunity if gap == 0 else 0
    lone = [p - base if p >= 0 else 8 for p, _, _ in (left, right)]
    coord = [reached, int(price == best), min(8, gap), 2.0**(-gap) if reached else 0.,
             min(4, max(-8, excess)), payoff, log2(1+width),
             log2(1 + count/n), sum(int(v[0] < 0) for v in (left, right)),
             min(8, min(lone)), min(8, max(lone)), int(reached and min(left[0], right[0]) < 0),
             int(gap == 1), int((left[0] < 0) != (right[0] < 0))]
    # A missing endpoint that already occurs in a pooled winner is
    # different from a missing endpoint with no observed production use.
    # Preserve the role association lost by sorting the two endpoint values.
    for exists in (False, True):
        subset = [r for r, v in ((a, left), (b, right)) if (v[0] >= 0) == exists]
        coord.extend([sum(float(r[f'usage{t}']) for r in subset),
                      sum(log2(1 + int(r[f'reach{t}'])) for r in subset)])
    # If the two purchases cannot co-occur, give the contact zero weight.
    # Otherwise one extra unit halves it. A strict win or a large shared
    # fraction raises the weight above the neutral co-usage threshold.
    value = coord[3] * (1 + .5 * int(excess > 0) + .25 * payoff)
    return coord, value


def exposure(rows):
    out = []
    for t in range(3):
        v = []
        for f in ('usage', 'reach', 'active'):
            nums = [float(r[f + str(t)]) for r in rows]
            if f == 'reach':
                nums = [log2(1 + n) for n in nums]
            if f == 'active':
                nums = [n / int(r['slots']) for n, r in zip(nums, rows)]
            v.extend((min(nums), max(nums), sum(x > 0 for x in nums)))
        out.append(v)
    return mat(out)


class Case:
    def __init__(self, record, known=None):
        self.name = record['case']
        panel, g = self.name.split('-')
        self.family = ('de-novo' if panel.startswith('step') else panel) + '-' + g
        self.nodes = nodes = record['nodes']
        self.pairs = pairs = record['pairs']
        self.key = [(self.name, r['a'], r['b']) for r in pairs]
        self.ids = i, j = np.array([(int(r['a']), int(r['b'])) for r in pairs]).T
        self.n = n = len(nodes)
        self.dormant = np.array([not int(r['shared']) for r in pairs])
        self.labels = labels([known[k] for k in self.key]) if known else None
        self.quality = mat([1024 * g + v for g, v in map(raw_price, pairs)])
        self.prior = (mat(record['burden']) + mat(record['palette'])) / 2
        self.bill = record['bill']
        self.projections = record['projections']
        self.sites = record['sites']
        raw, live, past, credit = [], [], [], []
        for k, r in enumerate(pairs):
            a, b = nodes[i[k]], nodes[j[k]]
            raw.append(fixed_controls(a, b, r, record))
            states = [activity(a, b, frame[k], t) for t, frame in enumerate(record['history'])]
            v = np.hstack((mat([x for x, _ in states]), exposure((a, b))))
            live.append(v[-1])
            past.append(np.hstack((v[2] - v[0], v[2] - v[1], v.mean(axis=0))))
            credit.append([x for _, x in states])
        self.design = {'now': mat(raw), 'live': np.hstack((raw, live)),
                       'rank': np.hstack((raw, live, past))}
        # Residualize on additive endpoint effects over admitted edges
        # only. Missing combinations have no observed price.
        x = mat(credit)
        incidence = np.eye(n)[i] + np.eye(n)[j]
        residual = x - incidence @ np.linalg.lstsq(incidence, x, rcond=1e-10)[0]
        self.matrices = np.zeros((3, n, n))
        self.matrices[:, i, j] = self.matrices[:, j, i] = residual.T
        self.scale = max(1e-6, np.linalg.norm(self.matrices) / np.sqrt(3))
        self.matrices /= self.scale
        self.grams = (mat(record['burden']), mat(record['palette']))
        self.features = {}

    def mask(self, task):
        return self.dormant if task == 'new' else np.ones(len(self.pairs), dtype=bool)

    def spectrum(self, mode):
        if mode in self.features:
            return self.features[mode]
        a, b, c = self.matrices
        K = self.prior / max(np.linalg.norm(self.prior), 1e-9)
        if mode == 'frozen':
            a, b = c, c
        elif mode == 'reverse':
            a, b = b, a
        elif mode == 'unweighted':
            K = np.zeros_like(K)
        elif mode.startswith('null'):
            # Preserve endpoint degree strata and the two earlier matrices
            # together. Break their address alignment with the current one.
            rng = Random(f'{self.name}/{mode}/T20')
            order = np.argsort(np.bincount(np.hstack(self.ids), minlength=self.n), kind='stable')
            perm = np.arange(self.n)
            for block in np.array_split(order, 2):
                shifted = list(block)
                rng.shuffle(shifted)
                perm[block] = shifted
            a, b = (s[np.ix_(perm, perm)] for s in (a, b))
        # One time step spans two donor edits. The site projection
        # contributes a stationary anchor to the rank-four operator.
        x, y = np.hstack((a, b, .5*K)), np.hstack((b, c, .5*K))
        u, s, vt = np.linalg.svd(x, full_matrices=False)
        k = min(4, np.count_nonzero(s > 1e-8))
        # Retain the full tied subspace at the cutoff.
        while k and k < len(s) and abs(s[k] - s[k-1]) < 1e-9:
            k += 1
        u, s, vt = u[:, :k], s[:k], vt[:k]
        transport = (y @ vt.T * (s / (s*s + .04))) @ u.T
        projector = u @ u.T
        def step(z):
            q = transport @ z
            return .5 * (q + q.T)
        one = step(c)
        two = step(one)
        diff = step(c - b)
        i, j = self.ids
        columns = [z[i, j] for z in (projector, projector @ c @ projector, one, two, two - c,
                                      diff, step(b) - c, (a @ b + b @ a), (b @ c + c @ b))]
        # Ordered site-pair lift contracted through the observed interaction.
        # Its symmetric version scores a pair by both endpoint similarities.
        for gram in (self.grams if mode != 'unweighted' else (K, K)):
            for snapshot in (c, two):
                columns.append((gram @ snapshot @ gram)[i, j])
        output = np.column_stack(columns)
        if not mode.startswith('null'):
            self.features[mode] = output
        return output


def load(path, known=None):
    data = {}
    if known:
        rows = read(known)
        data = {(r['case'], r['a'], r['b']): r for r in rows}
        check(len(data) == len(rows), 'duplicate labelled pairs')
    with path.open() as f:
        cases = [Case(json.loads(line), data) for line in f]
    if known:
        check(len(data) == sum(len(c.pairs) for c in cases), 'training cardinality')
    return cases


def ridge(x, y, strength):
    return np.linalg.solve(x.T @ x + strength * np.eye(x.shape[1]), x.T @ y)


class Model:
    def __init__(self, train, task):
        self.task = task
        masks = [c.mask(task) for c in train]
        col = TASKS.index(task)
        check(all(m.any() for m in masks), 'empty training case')
        def weighted(rows):
            return np.vstack([v / np.sqrt(m.sum()) for v, m in zip(rows, masks, strict=True)])
        def features(name):
            return weighted([norm(c.design[name][m]) for c, m in zip(train, masks)])
        y = np.hstack([(v - v.mean()) / np.sqrt(len(v))
                       for v in (c.labels[m, col] for c, m in zip(train, masks))])
        self.coef = {key: ridge(features(key), y, 2.) for key in ('now', 'live', 'rank')}
        x = features('rank')
        residual = y - x @ self.coef['rank']
        self.extra = {}
        for mode in ('dmd', 'frozen', 'reverse', 'unweighted'):
            z = weighted([norm(c.spectrum(mode)[m]) for c, m in zip(train, masks)])
            correction = ridge(x, z, .5)
            self.extra[mode] = correction, ridge(z - x @ correction, residual, 2.)

    def score(self, case, mode):
        mask = case.mask(self.task)
        raw = case.quality[mask]
        if mode == 'direct':
            return raw
        base = mode if mode in self.coef else 'rank'
        x = norm(case.design[base][mask])
        score = x @ self.coef[base]
        if base != mode:
            correction, coeff = self.extra['dmd' if mode.startswith('null') else mode]
            z = norm(case.spectrum(mode)[mask])
            score += (z - x @ correction) @ coeff
        return score


def ranks(model, case, mode):
    mask = case.mask(model.task)
    score = np.round(model.score(case, mode), decimals=8)
    check(np.isfinite(score).all(), 'nonfinite prediction')
    selected = np.flatnonzero(mask)
    # Secondary order is immediate score/count, then the menu IDs.
    order = np.lexsort((selected, -case.quality[mask], -score))
    return selected[order], score[order]


def freeze(train, held, output):
    models = {task: Model(train, task) for task in TASKS}
    predictions, ranking, bills = [], [], []
    for case in held:
        check(case.dormant.any(), 'no dormant candidates')
        bills.append([case.name, case.n, len(case.pairs), int(case.dormant.sum()), case.sites, case.projections,
                      *(case.bill[k] for k in ('build', 'products', 'tags', 'roots', 'joins', 'cached'))])
        for task in TASKS:
            for mode in (*CONTROLS, *(f'null{x}' for x in range(NULLS))):
                order, scores = ranks(models[task], case, mode)
                if mode in PRIMARY:
                    group, i, j = case.key[order[0]]
                    predictions.append((group, f'{mode}-{task}', i, j))
                # All nulls, including their entire candidate order, freeze
                # before the outcome labels exist.
                ranking.append([case.name, task, mode, ','.join(map(str, order))])
    table(output/'rankings.tsv', 'case task mode indices', ranking)
    table(output/'cost.tsv', 'case nodes pairs dormant sites projections build products tags roots joins cached', bills)
    table(output/'forecast.tsv', 'case method a b', predictions)


def main(root, output):
    train = load(output/'train.jsonl', root/'train/labels.tsv')
    check(len(train) == 36, 'wrong training cohort')
    held = load(output/'held.jsonl')
    check(len(held) == 24, 'wrong held cohort')
    freeze(train, held, output)
    records = [(digest(output/name), name)
               for name in ('forecast.tsv', 'rankings.tsv', 'cost.tsv', 'train.jsonl', 'held.jsonl')]
    for part in ('train', 'held'):
        for file in ('nodes.tsv', 'pairs.tsv', 'labels.tsv') if part == 'train' else ('nodes.tsv', 'pairs.tsv'):
            records.append((digest(root/part/file), 'temporal/'+part+'/'+file))
    for name in ('t20_modes.py', 't20_modes_chart.py', 't20_modes_protocol.txt'):
        records.append((digest(Path(__file__).with_name(name)), 'code/'+name))
    (output/'forecast.sha256').write_text(''.join(f'{h}  {name}\n' for h, name in records))
    print('sealed', digest(output/'forecast.sha256'))


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
