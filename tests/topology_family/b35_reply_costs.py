"""Charge the complete permission transitions separately from list-only queries."""
from collections import Counter, defaultdict
from statistics import median

from b29_reply_verify import key_table, record
from b35_reply_check import kind


METHODS = ('dense', 'envelope', 'demand', 'restore', 'eight', 'selected')
STEPS = ('activate', 'filter', 'target', 'mark', 'inside', 'price', 'reserve')
CHARGES = 'stage class method executed inside seeds outside products up down mark_reads total_reads'.split()
CLOCKS = 'stage class method count_ns mark_ns common_ns setup_ns total_ns dense_ppm'.split()
TOTALS = 'class method changes products reads lower_products paired_ppm'.split()
TIMES = 'class method changes count_ns mark_ns common_ns setup_ns total_ns faster paired_ppm'.split()


def labels(name):
    yield kind(name)
    if name.startswith('A'):
        n = int(name[1:])
        yield 'through8' if n <= 8 else 'through256' if n <= 256 else 'above256'
    if name == 'start' or name.startswith('P'):
        yield 'end_to_end'


def account(output, plan):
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
    for flow in plan.flow:
        name = flow['stage']
        warm = name != 'start'
        edges, active = int(flow['edges']), int(flow['active'])
        mark = requests.pop(name)
        local = {k: ns(name, 'local', k) for k in STEPS}
        common = sum(local[k] for k in ('activate', 'filter', 'target', 'price', 'reserve'))
        direct = ['full', 'demand', 'envelope']+(['restore'] if warm else [])
        options = {k: jobs.pop((name, k)) for k in direct}
        clocks = {k: ns(name, 'counts', k) for k in direct}
        n = build['arcs']
        for k in ('full', 'demand', 'envelope'):
            q = options[k]
            assert q['inside'] == active and q['read_up'] == n
            assert q['outside'] <= 2*active and q['read_down'] <= n and not q['seeds']
        assert options['full']['outside'] == 2*active and options['full']['read_down'] == n
        assert options['demand']['outside'] <= options['envelope']['outside']
        assert mark['active_reads'] <= mark['reads'] <= n
        if warm:
            patch = options['restore']
            assert patch['read_up'] == n and patch['read_down'] == options['demand']['read_down']
            assert edges <= patch['inside'] <= 2*active
            assert mark['restore_products'] <= patch['outside'] <= options['demand']['outside']
            assert mark['new_inputs'] <= patch['outside']
        assert clocks['demand'] > local['inside'] and clocks['envelope'] > local['inside']
        for k in ('full-prices', 'full-choose'):
            ns(name, 'unpaid', k)
        choose = 'restore' if mark['mode'] else 'demand'
        earlier = 'restore' if 0 < edges <= 8 else 'demand'
        routes = ('full', 'envelope', 'demand', 'restore' if warm else 'demand', earlier, choose)
        base_products = 3*active
        base_time = common + clocks['full'] + (opening if not warm else 0)
        for method, executed in zip(METHODS, routes, strict=True):
            measured = options[executed]
            arithmetic = [measured[k] for k in ('inside', 'seeds', 'outside')]
            count = sum(arithmetic)
            marking = executed in ('demand', 'restore')
            extra = mark['reads'] if marking else 0
            mark_ns = local['mark'] if marking else 0
            setup_ns = 0
            if not warm:
                setup_ns = opening + (setup if method == 'envelope' else 0)
                if method == 'envelope':
                    extra += envelope['reads']
            reads = measured['read_up']+measured['read_down']+extra
            total = setup_ns + common + mark_ns + clocks[executed]
            work.append([name, kind(name), method, executed, *arithmetic, count, measured['read_up'],
                         measured['read_down'], extra, reads])
            bills.append([name, kind(name), method, clocks[executed], mark_ns, common, setup_ns, total,
                          round(total/base_time*1_000_000)])
            for label in labels(name):
                key = label, method
                totals[key].update(changes=1, products=count, reads=reads, lower_products=int(count < base_products),
                                   count_ns=clocks[executed], mark_ns=mark_ns, common_ns=common, setup_ns=setup_ns,
                                   total_ns=total, faster=int(total < base_time))
                ratios[key].append((count/base_products, total/base_time))
    assert not any((time, jobs, requests))
    aggregate, elapsed = [], []
    for key, c in totals.items():
        terms, durations = zip(*ratios[key])
        aggregate.append([*key, *(c[k] for k in TOTALS[2:-1]), round(median(terms)*1_000_000)])
        elapsed.append([*key, *(c[k] for k in TIMES[2:-1]), round(median(durations)*1_000_000)])
    return dict(charges=work, cpu=bills, summary=aggregate, timings=elapsed)
