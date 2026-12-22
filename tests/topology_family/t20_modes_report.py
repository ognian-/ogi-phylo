"""Audit the sealed menu rankings. Scores are clustered by lineage, not pair."""

from collections import Counter, defaultdict
from pathlib import Path
from statistics import median
import json
import sys

import numpy as np
from t20_modes import (CONTROLS, PRIMARY, TASKS, NULLS, Model, check, digest, load, outcomes,
                       ranks, read, table)


def confirm(archive, output):
    for line in (output/'forecast.sha256').read_text().splitlines():
        h, name = line.split()
        if name.startswith('code/'):
            path = Path(__file__).with_name(name.split('/')[1])
        elif name.startswith('temporal/'):
            path = archive/name.split('/', 1)[1]
        else:
            path = output/name
        check(h == digest(path), f'changed prediction input {path}')
    check(len(read(output/'forecast.tsv')) == 96, 'incomplete forecasts')


def load_labels(archive, part):
    rows = read(archive/part/'labels.tsv')
    out = {}
    for r in rows:
        key = r['case'], r['a'], r['b']
        p, b, x, y = [int(r[k]) for k in ('price', 'base', 'left', 'right')]
        count = int(r['count'])
        shared = count + int(r['orig']) * (p == b) - int(r['left_count']) * (p == x) - int(r['right_count']) * (p == y)
        check(key not in out and 0 <= shared <= count and shared == int(r['shared']) and p <= min(x, y)
              and max(x, y) <= b, 'invalid joint outcome')
        out[key] = r
    return out


def evaluate(case, task, order, actual):
    ids = set(np.flatnonzero(case.mask(task)))
    check(ids == set(order) and len(ids) == len(order), 'improper ranked subset')
    values = [outcomes(actual[case.key[i]]) for i in order]
    gain, volume, share, joint = values[0]
    hits = [int(v[2] > 0) for v in values]
    positions = [i+1 for i, win in enumerate(hits) if win]
    ap = sum(j / p for j, p in enumerate(positions, 1)) / max(1, len(positions))
    return dict(pairs=len(order), positive=sum(hits), eligible=int(bool(positions)), gain=gain, volume=volume,
                strict=int(joint > 0), shared=int(share > 0), top4=sum(hits[:4]), top16=sum(hits[:16]),
                ap=ap, first=positions[0] if positions else 0)


def test(train, held, archive, output):
    picks = {(r['case'], r['method']): (int(r['a']), int(r['b'])) for r in read(output/'forecast.tsv')}
    duties = {(r['case'], r['task'], r['mode']): list(map(int, r['indices'].split(',')))
              for r in read(output/'rankings.tsv')}
    check(len(duties) == len(held) * 2 * (len(CONTROLS)+NULLS), 'ranking ledger')
    training = load_labels(archive, 'train')
    labels = load_labels(archive, 'held')
    check(len(labels) == sum(len(c.pairs) for c in held), 'held labels')
    models = {task: Model(train, task) for task in TASKS}
    for c in held:
        for task in TASKS:
            for mode in (*CONTROLS, *(f'null{x}' for x in range(NULLS))):
                order = duties[c.name, task, mode]
                if mode in PRIMARY:
                    group, i, j = c.key[order[0]]
                    check((int(i), int(j)) == picks[group, mode+'-'+task], 'intervention drift')
                if mode in CONTROLS:
                    check(list(ranks(models[task], c, mode)[0]) == order, 'recomputed order differs')
                yield 'held', c, task, mode, order, evaluate(c, task, order, labels)
    # A repeated step8/step20 acquisition has the same six parents.
    families = sorted({c.family for c in train})
    check(len(families) == 30, 'training clusters')
    for family in families:
        study = [c for c in train if c.family != family]
        for task in TASKS:
            fit = Model(study, task)
            for c in train:
                if c.family != family:
                    continue
                for mode in CONTROLS:
                    order, _ = ranks(fit, c, mode)
                    yield 'history', c, task, mode, order, evaluate(c, task, order, training)


def f(x):
    return f'{x:.7f}'


def summary(records):
    total = sum((Counter(r) for r in records), Counter())  # Positive counts only
    # Volume can have either sign. Keep all signed changes in the sum.
    return (len(records), *(total[k] for k in ('pairs', 'positive', 'eligible', 'gain')),
            f(sum(v['volume'] for v in records)),
            *(total[k] for k in ('strict', 'shared', 'top4', 'top16')),
            f(total['ap'] / max(1, total['eligible'])))


def sign_test(differences):
    # Exact probability for a symmetric sign at each nonzero family
    # contrast. The exchangeability assumption is descriptive here.
    import math
    n = sum(v != 0 for v in differences)
    win = sum(v > 0 for v in differences)
    return win, n-win, len(differences)-n, f(min(1., 2 * sum(math.comb(n, k) for k in range(min(win, n-win)+1))/2**n))


def summarize(out, records):
    groups, raw, detail = defaultdict(list), defaultdict(dict), []
    for cohort, c, task, mode, order, metric in records:
        groups[cohort, task, mode].append(metric)
        if cohort == 'held':
            raw[task, mode][c.name] = (c.family, metric)
            if mode in CONTROLS:
                name, a, b = c.key[order[0]]
                detail.append([name, task, mode, a, b, metric['first'], metric['gain'], f(metric['volume']),
                               metric['strict'], metric['shared'], metric['top4'], f(metric['ap'])])
    rows = []
    for key, metrics in groups.items():
        cohort, task, mode = key
        if mode in CONTROLS:
            rows.append([*key, *summary(metrics)])
    header = 'cohort task mode groups pairs shared_positive positive_groups points log2ratio strict_joint hit1 hit4 hit16 MAP'
    table(out/'t20-modes-summary.tsv', header, rows)
    table(out/'t20-modes-rank.tsv', 'case task mode a b first points log2ratio strict_joint hit1 hit4 AP', detail)
    controls = []
    for task in TASKS:
        for field in ('gain', 'volume', 'shared', 'top4', 'ap'):
            def aggregate(method):
                values = raw[task, method].values()
                return sum(r[field] for _, r in values) / (max(1, sum(r['eligible'] for _, r in values))
                                                        if field == 'ap' else 1)
            changes = Counter()
            for group, (family, value) in raw[task, 'dmd'].items():
                changes[family] += value[field] - raw[task, 'rank'][group][1][field]
            controls_null = [aggregate(f'null{i}') for i in range(NULLS)]
            spectral = aggregate('dmd')
            check(len(changes) == 20, 'held lineage grouping')
            controls.append([task, field, f(aggregate('rank')), f(spectral), *sign_test(changes.values()),
                             f(min(controls_null)), f(median(controls_null)), f(max(controls_null)),
                             sum(q >= spectral - 1e-10 for q in controls_null), NULLS])
    table(out/'t20-modes-controls.tsv',
          'task metric scalar dmd wins losses ties sign_p null_min null_median null_max null_at_least permutations', controls)


def activation(archive, out):
    counts, bills, episodes = defaultdict(Counter), [], []
    margins = defaultdict(Counter)
    for part in ('train', 'held'):
        labels = load_labels(archive, part)
        for group in map(json.loads, (out/f'{part}.jsonl').read_text().splitlines()):
            bill = group['bill']
            bills.append([part, group['case'], len(group['nodes']), len(group['pairs']), group['sites'],
                          group['projections'], *(bill[k] for k in ('build','products','tags','roots','joins','cached'))])
            for i, edge in enumerate(group['pairs']):
                key = group['case'], edge['a'], edge['b']
                target = labels[key]
                gain, volume, share, strict = outcomes(target)
                def state(chart):
                    if chart[3][0] < 0:
                        return 'missing' + str(sum(r[0] >= 0 for r in chart[1:3])), None
                    g = chart[3][0] - min(r[0] for r in chart if r[0] >= 0)
                    return ('live' if g == 0 else 'near' if g == 1 else 'far'), g
                before, gaps = zip(*(state(frame[i]) for frame in group['history']))
                zone = before[-1]
                check((zone == 'live') == bool(int(edge['shared'])), 'inconsistent current event')
                name = group['case'].split('-')[0]
                for panel in ('all', name):
                    counts[part, panel, zone].update(pairs=1, active=share > 0, improvements=gain > 0,
                                                     necessary=strict > 0, reopened=share > 0 and 'live' in before[:-1])
                    gap = zone if gaps[-1] is None else str(gaps[-1])
                    margins[part, panel, gap].update(pairs=1, active=share > 0,
                                                      joint_gain=share > 0 and gain > 0, necessary=strict > 0)
                if zone != 'live' and share:
                    episodes.append([part, *key, *before, gain, strict, target['shared'], target['count'],
                                     *('-' if x is None else x for x in gaps)])
    table(out/'t20-modes-cost.tsv', 'part case nodes pairs sites projections build products tags roots joins cached', bills)
    table(out/'t20-modes-activation.tsv', 'part panel zone pairs future_joint strict_price strict_joint revived',
          [[*key, *map(int, counts[key].values())] for key in sorted(counts)])
    table(out/'t20-modes-new.tsv',
          'part case a b past middle now points strict_joint shared count margin_minus4 margin_minus2 margin_now', episodes)
    table(out/'t20-modes-margin.tsv', 'part panel gap pairs future_joint joint_and_gain strict_joint',
          [[*key, *map(int, margins[key].values())] for key in sorted(margins)])


def main(archive, out):
    confirm(archive, out)
    train = load(out/'train.jsonl', archive/'train/labels.tsv')
    held = load(out/'held.jsonl')
    records = list(test(train, held, archive, out))
    summarize(out, records)
    activation(archive, out)
    confirm(archive, out)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
