"""Charge shared steps once, compare count routes, and keep machine times apart."""
from collections import Counter, defaultdict
from statistics import median

from b29_reply_verify import key_table, record
from b34_reply_check import group


METHODS = ('full', 'scan', 'prior', 'cache', 'envelope', 'demand', 'restore', 'selected')
STEPS = ('activate', 'filter', 'target', 'mark', 'inside', 'price', 'reserve')
CHARGES = ('stage class method executed inside seeds outside products reads_up reads_down mark_reads total_reads').split()
CLOCKS = ('stage class method count_ns mark_ns common_ns setup_ns total_ns cache_ppm').split()
TOTALS = ('class method stages marked restored omitted_positive new_parents restored_products active_menus kept '
          'cells held purchases products reads fewer_products products_ppm').split()
TIMES = ('class method stages direct_inside_ns count_ns mark_ns common_ns setup_ns total_ns lower paired_ppm').split()


def labels(name):
    kind = group(name)
    yield kind
    if kind in ('individual', 'pooled'):
        yield 'histories'


def work_checks(name, build, active, edges, marks, options):
    n = build['arcs']
    for k in ('full', 'demand', 'envelope'):
        q = options[k]
        assert q['inside'] == active and q['read_up'] == n
        assert q['outside'] <= 2*active and q['read_down'] <= n and not q['seeds']
    assert options['full']['outside'] == 2*active and options['full']['read_down'] == n
    assert options['demand']['outside'] <= options['envelope']['outside']
    assert marks['active_reads'] <= marks['reads'] <= n
    if name not in ('start', 'reset'):
        scan, patch = options['scan'], options['restore']
        assert scan['read_up'] == n and scan['seeds'] == scan['inside']+edges
        assert scan['read_down'] <= n and scan['outside'] <= 2*active
        assert patch['inside'] == scan['inside'] and patch['read_up'] == (n if edges else 0)
        expected = options['demand']['read_down'] if edges or marks['restored'] else 0
        assert patch['read_down'] == expected
        assert marks['restore_products'] <= patch['outside'] <= options['demand']['outside']
        assert marks['new_inputs'] <= patch['outside']
        if not edges:
            assert not patch['inside'] and patch['outside'] == marks['restore_products'] and not patch['seeds']
    if name == 'union':
        assert not options['demand']['read_down'] and not options['demand']['outside']


def account(output, plan, cases):
    time = key_table(output/'time.tsv', 'stage', 'part', 'method')
    jobs = key_table(output/'work.tsv', 'stage', 'method')
    requests = key_table(output/'requests.tsv', 'stage')
    build = record(output/'build.tsv')
    envelope = record(output/'envelope.tsv')
    work, bills = [], []
    totals, ratios = defaultdict(Counter), defaultdict(list)

    def ns(stage, part, method):
        value = time.pop((stage, part, method))['cpu_ns']
        assert value > 0
        return value

    opening = sum(ns('start', 'setup', k) for k in ('read', 'catalogue', 'streams'))
    setup = ns('start', 'setup', 'envelope')
    for flow, case in zip(plan.flow, cases, strict=True):
        name = flow['stage']
        assert name == case[0]
        warm = name not in ('start', 'reset')
        edges, active = int(flow['edges']), int(flow['active'])
        mark = requests.pop(name)
        local = {k: ns(name, 'local', k) for k in STEPS}
        # Targets include the intact lists used by the guard. Charge the
        # complete shared preparation even to dense and static baselines.
        common = sum(local[k] for k in ('activate', 'filter', 'target', 'price', 'reserve'))
        direct = ['full', 'demand', 'envelope']+(['scan', 'restore'] if warm else [])
        options = {k: jobs.pop((name, k)) for k in direct}
        clocks = {k: ns(name, 'counts', k) for k in direct}
        work_checks(name, build, active, edges, mark, options)
        assert clocks['demand'] > local['inside'] and clocks['envelope'] > local['inside']
        for k in ('full-prices', 'full-choose'):
            ns(name, 'unpaid', k)
        prior = 'scan' if warm and edges <= 8 else 'full'
        cache = prior
        if warm and not edges:
            cache = 'copy'
            clocks[cache] = ns(name, 'local', 'dense_copy')
            options[cache] = {k: 0 for k in options['full']}
        chosen = 'restore' if mark['mode'] else 'demand'
        routes = ('full', 'scan' if warm else 'full', prior, cache, 'envelope', 'demand',
                  'restore' if warm else 'demand', chosen)
        base_products = sum(options[cache][k] for k in ('inside', 'seeds', 'outside'))
        base_time = common + clocks[cache] + (opening if name == 'start' else 0)
        for method, executed in zip(METHODS, routes, strict=True):
            measured = options[executed]
            arithmetic = [measured[k] for k in ('inside', 'seeds', 'outside')]
            count = sum(arithmetic)
            marking = executed in ('demand', 'restore')
            extra = mark['reads'] if marking else 0
            mark_ns = local['mark'] if marking else 0
            setup_ns = 0
            if name == 'start':
                setup_ns = opening + (setup if method == 'envelope' else 0)
                if method == 'envelope':
                    extra += envelope['reads']
            reads = measured['read_up']+measured['read_down']+extra
            total = setup_ns + common + mark_ns + clocks[executed]
            work.append([name, group(name), method, executed, *arithmetic, count, measured['read_up'],
                         measured['read_down'], extra, reads])
            bills.append([name, group(name), method, clocks[executed], mark_ns, common, setup_ns, total,
                          round(total/base_time*1_000_000)])
            for label in labels(name):
                key = label, method
                totals[key].update(stages=1, marked=mark['marked'], restored=mark['restored'],
                                   omitted_positive=mark['omitted_positive'], new_parents=mark['new_parents'],
                                   restored_products=mark['restore_products'], active_menus=case[2], kept=case[5],
                                   cells=case[6], held=case[7], purchases=case[-3], products=count, reads=reads,
                                   fewer_products=int(count < base_products), direct_inside_ns=local['inside'],
                                   count_ns=clocks[executed], mark_ns=mark_ns, common_ns=common, setup_ns=setup_ns,
                                   total_ns=total, lower=int(total < base_time))
                ratios[key].append((count/base_products if base_products else None, total/base_time))
    assert not any((time, jobs, requests))
    aggregate, elapsed = [], []
    for key, c in totals.items():
        terms, durations = zip(*ratios[key])
        ratio = '-' if None in terms else round(median(terms)*1_000_000)
        aggregate.append([*key, *(c[k] for k in TOTALS[2:-1]), ratio])
        elapsed.append([*key, *(c[k] for k in TIMES[2:-1]), round(median(durations)*1_000_000)])
    return work, bills, aggregate, elapsed
