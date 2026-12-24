"""Combine independently charged counts, activation and local panel quotes."""
from collections import defaultdict
from statistics import median

from b29_reply_verify import emit, key_table, must_reject, rows
from b31_reply_fit import CHANNELS, FIELDS, PANELS, PPM, observations, options


def classify(stage):
    return 'prefix' if stage.startswith(('A', 'double')) else 'bulk'


def choice(policy, panel, n):
    cut, small, large = policy[panel]
    return small if n <= cut else large


def verify_routes(path, chart, policy):
    commits = list(rows(path / 'routes.tsv'))
    stages = list(rows(path / 'flow.tsv'))

    def validate(routes):
        assert len(routes) == len(stages)*len(CHANNELS)
        for k, item in enumerate(routes):
            flow = stages[k // len(CHANNELS)]
            panel = CHANNELS[k % len(CHANNELS)]
            assert item['stage'] == flow['stage'] and item['panel'] == panel
            n = int(item['edges'])
            assert n == int(flow['edges'])
            expected = choice(policy, panel, n) if chart == 'B31' else 'direct'
            assert expected == item['method']
    validate(commits)
    must_reject(validate, [dict(commits[0], method='damaged'), *commits[1:]])


def charges(path, chart, policy, evidence, totals, summary):
    verify_routes(path, chart, policy)
    stages = list(rows(path / 'flow.tsv'))
    times = key_table(path / 'time.tsv', 'stage', 'part', 'method')
    data = defaultdict(dict)
    for r in observations(path):
        evidence.append([chart, *r])
        data[r[0], r[1]][r[3]] = r[4:]
    # A hindsight constant is chosen separately per channel, once for this
    # whole chart. It includes the cost of processing the empty unpaid union.
    fixed = {p: min(options(p), key=lambda m: sum(data[r['stage'], p][m][1] for r in stages))
             for p in CHANNELS}
    aggregate = defaultdict(list)
    for item in stages:
        stage, n = item['stage'], int(item['edges'])
        size = classify(stage)
        current = {}
        for panel in CHANNELS:
            offers = data[stage, panel]
            name = choice(policy, panel, n)
            # Fixed policy from the prior experiment, extended to the new dense panel.
            if panel == 'counts':
                old = 'scan' if stage.startswith('double') else 'direct'
            else:
                old = 'proof' if panel not in ('historical', 'unpaid') or stage.startswith('double') else 'direct'
            direct = offers['direct'][1]
            active, local, ratio, wins, pairs = offers[name]
            oracle = min(v[1] for v in offers.values())
            amounts = direct, offers[old][1], offers[fixed[panel]][1], local, oracle
            current[panel] = amounts
            totals.append([chart, stage, size, panel, n, active, old, fixed[panel], name, *amounts, ratio, wins, pairs])
            if active:
                for group in (size, 'all'):
                    aggregate[group, panel].append((*amounts, ratio, wins, pairs))
        activation = times[stage, 'counts', 'activate']['cpu_ns']
        for panel, parts, setup in (('local', PANELS, 0), ('combined', CHANNELS, activation)):
            amounts = [setup + sum(current[k][i] for k in parts) for i in range(5)]
            ratio = round(PPM*amounts[3]/amounts[0])
            totals.append([chart, stage, size, panel, n, 1, '-', '-', '-', *amounts, ratio, 0, 0])
            for group in (size, 'all'):
                aggregate[group, panel].append((*amounts, ratio, 0, 0))
    for (group, panel), measures in aggregate.items():
        cols = list(zip(*measures, strict=True))
        sums = list(map(sum, cols[:5]))
        summary.append([chart, group, panel, len(measures), *sums,
                        round(PPM*sums[3]/sums[0]), round(median(cols[5])),
                        sum(v < PPM for v in cols[5]), sum(cols[6]), sum(cols[7])])


def report(work, policy, check):
    evidence, totals, summary = [], [], []
    for chart in ('B30', 'B31'):
        charges(work / chart, chart, policy, evidence, totals, summary)
    emit(work / 'reply-observations.tsv', ['chart', *FIELDS], evidence, check)
    clocks = 'direct_ns previous_ns constant_ns routed_ns oracle_ns'
    emit(work / 'reply-charges.tsv',
         ('chart stage size panel edges active previous constant routed ' + clocks
          + ' paired_ppm pair_wins pairs').split(), totals, check)
    emit(work / 'reply-costs.tsv',
         ('chart size panel updates ' + clocks + ' total_ppm median_ppm faster pair_wins pairs').split(),
         summary, check)
