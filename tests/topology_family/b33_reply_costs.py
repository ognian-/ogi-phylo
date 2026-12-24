"""Reconcile rotated CPU observations, selections and physical count times."""
from collections import Counter, defaultdict
from statistics import median

from b29_reply_verify import emit, key_table, rows
from b32_reply_costs import group as prior_group
from b33_reply_books import METHODS

CLOCK = ('route_ns', 'filter_ns', 'price_ns', 'reserve_ns', 'other_ns', 'dispose_ns')
CONTROLS = ('screen', 'guard', 'probe', 'carry')


def group(stage):
    return 'cold' if stage == 'start' else prior_group(stage)


def labels(bucket, guard):
    yield bucket
    if bucket in ('paired', 'pooled'):
        yield 'histories'
    if bucket == 'small':
        yield 'small-guard' if guard else 'small-screen'


def report(work, check):
    output = work/'B33'
    raw = key_table(output/'trials.tsv', 'stage', 'round', 'method')
    times = key_table(output/'time.tsv', 'stage', 'part', 'method')
    methods = key_table(output/'methods.tsv', 'stage', 'method')
    paid, local, totals = [], [], defaultdict(Counter)
    paired = defaultdict(list)
    setup = sum(times['start', 'setup', k]['cpu_ns'] for k in ('read', 'project', 'boards'))
    for i, stage in enumerate([{'stage': 'start'}, *rows(output/'flow.tsv')]):
        name = stage['stage']
        bucket = group(name)
        groups = list(labels(bucket, methods[name, 'probe']['guard']))
        runs, samples = {}, {}
        for method in METHODS:
            clocks = []
            for r in range(len(METHODS)):
                entry = raw.pop((name, str(r), method))
                p = entry.pop('position')
                assert 0 <= p < len(METHODS) and METHODS[(i+r+p) % len(METHODS)] == method
                assert entry.keys() == set(CLOCK) and min(entry.values()) > 0
                clocks.append(entry)
            samples[method] = [round(median(v[k] for v in clocks)) for k in CLOCK]
            runs[method] = [sum(v.values()) for v in clocks]
        activation, scan, full = 0, 0, 0
        count = setup
        selected = 'project'
        if i:
            activation, full, scan = (times[name, 'counts', m]['cpu_ns'] for m in ('activate', 'full', 'scan'))
            selected = 'scan' if int(stage['edges']) <= 8 else 'full'
            count = scan if selected == 'scan' else full
        paid.append([name, bucket, activation, scan, full, selected, count])
        for method in METHODS:
            cost = methods.pop((name, method))
            trial = runs[method]
            expense = round(median(trial))
            shared = times['start', 'setup', 'shared']['cpu_ns'] if not i and method in METHODS[4:] else 0
            combined = activation + count + shared + expense
            row = [name, bucket, method, *samples[method], expense, shared, combined]
            for ref in CONTROLS:
                pairs = list(zip(trial, runs[ref], strict=True))
                ratio = median(a/b for a, b in pairs)
                for label in groups:
                    paired[label, method, ref].append(ratio)
                row.extend([round(1e6*ratio), sum(a < b for a, b in pairs)])
            local.append(row)
            guard = median(runs['guard']) < median(runs['screen'])
            for label in groups:
                totals[label, method].update(stages=1, guard=cost['guard'], held=cost['held'], active=cost['retained'],
                                             quoted_ns=expense, total_ns=combined, guard_faster=int(guard),
                                             chose_lower=int(cost['guard'] == guard))
    assert not raw and not methods
    emit(work/'reply-count-times.tsv', 'stage group activation_ns scan_ns full_ns choice charged_ns'.split(),
         paid, check)
    columns = ['stage', 'group', 'method', *CLOCK, 'quoted_ns', 'shared_ns', 'total_ns']
    for k in CONTROLS:
        columns += [k+'_ppm', k+'_wins']
    emit(work/'reply-costs.tsv', columns, local, check)
    names = 'stages guard held active quoted_ns total_ns'.split()
    output = []
    for (bucket, method), b in totals.items():
        stats = [b['guard_faster'], b['chose_lower']] if method in METHODS[:4] and bucket != 'cold' else ['-', '-']
        output.append([bucket, method, *(b[k] for k in names), *stats])
    emit(work/'reply-overview.tsv', ['group', 'method', *names, 'guard_faster', 'chose_lower'], output, check)

    ratios = [[label, method, ref, len(v), sum(x < 1 for x in v), round(1e6*median(v))]
              for (label, method, ref), v in paired.items() if method != ref]
    emit(work/'reply-ratios.tsv', 'group method reference stages lower paired_ppm'.split(), ratios, check)


def summary(work, check):
    # Histories is the combined subtotal of the paired and pooled rows.
    totals = defaultdict(Counter)
    bills = key_table(work/'B33/methods.tsv', 'stage', 'method')
    for r in rows(work/'reply-shape.tsv'):
        bucket, stage = r['group'], r['stage']
        record = Counter({k: int(v) for k, v in r.items() if k not in ('chart', 'stage', 'group')})
        probe = bills[stage, 'probe']
        buy = bills[stage, 'buy-probe']
        record.update(stages=1, full_guard=probe['guard'], buy_guard=buy['guard'], full_held=probe['held'],
                      buy_held=buy['held'], full_dots=probe['dots'], buy_dots=buy['dots'],
                      full_terms=probe['terms'], buy_terms=buy['terms'], static=bills[stage, 'static']['retained'])
        for label in labels(bucket, probe['guard']):
            totals[label].update(record)
    columns = list(totals['cold'])
    emit(work/'reply-summary.tsv', ['group', *columns], ([k, *(v[m] for m in columns)] for k, v in totals.items()), check)
