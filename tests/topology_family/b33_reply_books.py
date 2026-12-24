"""Reconstruct B33 route commitments and purchases without native role IDs."""
from collections import Counter
from functools import cache

from b29_reply_verify import must_reject
from b30_reply_verify import REASONS
from b32_reply_quote import reuse
from b32_reply_shape import degree, possible, reservation, screen


METHODS = ('guard', 'screen', 'size', 'probe', 'static', 'restart', 'carry', 'buy-probe')
SHAPE = ('live offers input eligible components candidates retained conflict contacts kept_contacts ties kept_ties '
         'reserved kept_reserved balanced purchases lost_if_local added_if_local').split()


def paid_tests(a, b):
    for j, (old, new) in enumerate(zip(zip(*a.paid), zip(*b.paid), strict=True), 1):
        if old != new:
            return j
    return j


def routing(route, method, edges, source, old, current, cost):
    count = len(source)
    warm = old is not None and count != 0
    guard = warm and (method == 'guard' or method == 'size' and edges <= 4)
    sample = same = tests = 0
    if warm and method in ('probe', 'buy-probe') and edges <= 64:
        sample = min(count, 64)
        ids = sorted(source, key=lambda x: int(x, 16))
        for j in range(sample):
            m = ids[j*count//sample]
            if m in current:
                same += old[m].paid == current[m].paid
                tests += paid_tests(old[m], current[m])
            else:
                # A retired menu lost an intact offer. Its positive role
                # changes at least one paid coordinate at that middle.
                assert len(old[m].paid[0]) == 1
                tests += 1
        guard = 4*same >= sample
    assert route['products'] == edges and route['rows'] == count
    assert route['sample'] == sample and route['same'] == same and route['guard'] == guard
    assert tests == route['state_tests']
    for name in ('sample', 'same', 'state_tests', 'guard'):
        assert route[name] == cost[name]


def early(source, rights):
    probes = 0
    for offers in source.values():
        hits = 0
        for a, b in sorted(offers):
            probes += 1
            if a not in rights and b not in rights:
                hits += 1
                if hits == 2:
                    break
    return probes


@cache
def literal(offers):
    valid, effort = degree(offers)
    assert valid == possible(offers)
    if len(offers) >= 3 and not valid and not effort:
        # Native counts a test for every cell of a complete rectangle.
        effort = len(offers)
    return valid, effort


def shared(stock):
    def names(v):
        return {x for q in v for x in q}
    freq = Counter(n for row in stock.values() for n in names(row))
    return {m: {n for n in names(row) if freq[n] > 1} for m, row in stock.items()}


def gate(source, current, links, warm):
    eligible = {m: current[m] for m in source.keys() & current.keys()}
    keep, core, _, groups = screen(eligible)
    cached, effort, probes = 0, 0, 0
    names = Counter()
    for m, sale in eligible.items():
        valid, probes_here = literal(frozenset(sale))
        assert valid == (m in core)
        if warm and sale == source[m]:
            cached += 1
        else:
            effort += probes_here
        probes += len(links[m])
        if links[m]:
            names.update(links[m] & {x for q in sale for x in q})
    return keep, core, dict(input=len(source), eligible=len(eligible), retained=len(keep),
                            candidates=len(core), conflict=len(keep-core), components=groups, cached=cached,
                            degree_tests=effort, link_tests=probes, joins=names.total()-len(names),
                            scans=sum(map(len, source.values())))


def direct(source, current, rights):
    keep = source.keys() & current.keys()
    return keep, dict(input=len(source), eligible=len(keep), retained=len(keep), candidates=0,
                      conflict=0, components=0, cached=0, degree_tests=0, link_tests=0, joins=0,
                      scans=early(source, rights))


def price_work(stock, before, book, keep, guard):
    expected = Counter()
    equal = equal_cells = 0
    for m in keep:
        row = book[m]
        expected['singles'] += len(row.lower) + len(row.upper)
        expected['cells'] += len(row.contacts)
        if guard:
            prev = before[m]
            expected['paid_checks'] += paid_tests(prev, row)
            if prev == row:
                equal += 1
                equal_cells += len(row.contacts)
            expected[REASONS[reuse(prev, row)]] += 1
            continue
        expected['refresh'] += 1
        if len(row.contacts) == len(row.intact):
            expected['flat'] += 1
        elif len(row.intact) <= 8:
            base = stock[m]
            if len({l for l, _ in base})*len({u for _, u in base}) > 64:
                continue
            expected['negative'] += not row.ties
            for q, v in row.contacts.items():
                if v and q not in row.intact:
                    for intact in row.intact:
                        expected['comparisons'] += 1
                        if row.prices[q] == row.prices[intact]:
                            break
                    if row.prices[q] == row.prices[intact]:
                        break
    return expected, equal, equal_cells


def check_cost(cost, gate_counts, predictions, fresh):
    expected, equal, equal_cells = predictions
    for name, value in gate_counts.items():
        assert cost[name] == value, (name, value, cost[name])
    assert min(cost.values()) >= 0
    assert sum(cost[k] for k in REASONS) == cost['retained']
    for name in (*REASONS, 'paid_checks', 'flat', 'negative', 'comparisons'):
        assert cost[name] == expected[name], (name, cost[name], expected[name])
    assert cost['dots'] + cost['held_cells'] == expected['cells']
    assert cost['singles'] <= cost['terms'] <= fresh['terms']
    assert cost['held'] <= min(cost['unchanged'], equal) and cost['held_cells'] <= equal_cells
    if not cost['guard']:
        assert not any(cost[k] for k in ('role_probes', 'factor_tests', 'price_tests'))
    if cost['held']:
        assert cost['role_probes'] >= cost['held']*4
        assert cost['singles'] < expected['singles']
    else:
        assert cost['singles'] == expected['singles']


def verify(stage, edges, stock, links, rights, active, board, reserved, buys, parent,
           first, kept_row, routes, bills, fresh, mids, effect):
    if parent is None:
        before, prior, retained = None, stock, stock
    else:
        before, prior, retained = parent
    keep, core, carry_counts = gate(retained, active, links, parent is not None)
    all_keep, all_core, rebuilt = gate(stock, active, links, False)
    assert keep == all_keep and core == all_core
    assert set(keep) <= retained.keys()
    balanced = {m for m, row in board.items() if row.sides and all(row.sides)}
    tied = {m for m, row in board.items() if row.ties}
    assert balanced <= core <= keep
    expected = ','.join(f'{i}:{int(m in core)}' for i, m in enumerate(mids) if m in keep) or '-'
    assert kept_row == dict(stage=stage, markets=expected)
    allowed, selected = reservation(board, keep)
    assert allowed == reserved & keep and selected == buys
    _, local = reservation(board, core)
    full, full_counts = direct(prior, active, rights)
    assert full == active.keys()
    if parent is None:
        static, static_counts = keep, rebuilt
    else:
        static, static_counts = direct(first, active, rights)
        assert keep <= static
        assert reservation(board, static) == (reserved & static, buys)
        assert full_counts['scans'] == effect['scans']
    plans = [(prior, full, full_counts)]*4 + [
        (first, static, static_counts), (stock, all_keep, rebuilt),
        (retained, keep, carry_counts), (retained, keep, carry_counts)]
    cached = {}
    invoices = {}
    for method, (source, priced, counts) in zip(METHODS, plans, strict=True):
        cost = invoices[method] = bills.pop((stage, method))
        rule = routes.pop((stage, method))
        routing(rule, method, edges, source, before, board, cost)
        if stage == 'joint' and method == 'probe':
            must_reject(routing, dict(rule, guard=1-rule['guard']), method, edges, source, before, board, cost)
        assert cost['tied'] == len(priced & tied)
        assert cost['admitted'] == len(priced & reserved) and cost['balanced'] == len(selected)
        key = frozenset(priced), cost['guard']
        if key not in cached:
            cached[key] = price_work(stock, before, board, priced, cost['guard'])
        check_cost(cost, counts, cached[key], fresh)
        if stage == 'start' and method == 'carry':
            must_reject(check_cost, dict(cost, retained=cost['retained']+1), counts, cached[key], fresh)
        if priced == full and not cost['guard']:
            assert cost['terms'] == fresh['terms'] and cost['dots'] == fresh['cells']
    # The dynamic full-book methods must match the chosen primitive in
    # every counter except the additional pre-price route probes.
    for name in ('size', 'probe'):
        bill = invoices[name]
        ref = invoices['guard' if bill['guard'] else 'screen']
        for k in bill.keys()-{'sample', 'same', 'state_tests'}:
            assert bill[k] == ref[k]
    if parent:
        assert invoices['guard']['held'] <= effect['same_paid'] - effect['stale']
        for k, field in [('flat', 'rectangle'), ('negative', 'negative'), ('comparisons', 'comparisons')]:
            assert invoices['screen'][k] == effect[field]
    result = [len(active), sum(map(len, active.values())), len(retained), carry_counts['eligible'],
              carry_counts['components'], len(core), len(keep), len(keep-core), fresh['cells'],
              sum(len(board[m].prices) for m in keep), len(tied), len(tied & keep), len(reserved),
              len(allowed), len(balanced), len(selected), len(set(selected)-set(local)),
              len(set(local)-set(selected))]
    return {m: active[m] for m in keep}, result
