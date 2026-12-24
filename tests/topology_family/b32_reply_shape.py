"""Retrospective purchase-only screen. It cannot replace a full tie inventory."""
from collections import Counter, defaultdict
from functools import cache
from itertools import product
from time import thread_time_ns

from b29_reply_verify import emit
from b31_reply_fixture import other
from b32_reply_quote import quote


FIELDS = ('live offered input checked carried eligible_offers components with_shape priced conflict_only '
          'cells retained_cells comparisons ties retained_ties reserved retained_reserved '
          'balanced purchases lost_if_local added_if_local').split()
SAMPLE = ('start', 'joint', 'follow', 'base', 'S-all', 'C-all', 'repeat', 'union')
CLOCK = 'chart stage round position method cpu_ns'.split()


def degree(offers):
    left, right = Counter(), Counter()
    for x, y in offers:
        left[x] += 1
        right[y] += 1
    probes = 0
    if len(offers) < 3 or len(left)*len(right) == len(offers):
        return False, probes
    for x in sorted(left):
        for y in sorted(right):
            probes += 1
            if (x, y) not in offers and left[x]+right[y] < len(offers):
                return True, probes
    return False, probes


def possible(offers):
    """Literal existence of both legs, without considering any of the prices."""
    def apart(a, b):
        return a[0] != b[0] and a[1] != b[1]
    outside = set(product({x for x, _ in offers}, {y for _, y in offers})) - offers
    for a in offers:
        if not any(apart(a, s) for s in offers):
            continue
        for b in outside:
            if any(s != a and apart(b, s) for s in offers):
                return True
    return False


def inventory():
    for k in (2, 3, 4):
        cells = tuple(product(range(k), repeat=2))
        good, bad = 0, 0
        for mask in range(1 << len(cells)):
            offers = {p for j, p in enumerate(cells) if (mask >> j) & 1}
            passed, _ = degree(offers)
            assert passed == possible(offers)
            good += passed
            bad += not passed
        yield [k, good+bad, good, bad]


def reservation(board, keep):
    used = set()
    ranked = sorted((m for m in keep if board[m].leads),
                    key=lambda m: (-board[m].prices[board[m].leads[0]], int(m, 16)))
    allowed, balanced = set(), []
    for m in ranked:
        z = board[m]
        need = {*z.upper, *z.lower}
        if need & used:
            continue
        used.update(need)
        allowed.add(m)
        if all(z.sides):
            side, q = z.best[0]
            balanced.append((m, *z.leads[side], *q, z.joint[side, q]))
    return allowed, balanced


def screen(menus):
    """Require a structural witness somewhere in the shared-right component."""
    graph = defaultdict(set)
    owners = {}
    probes = 0
    candidate = set()
    for m, offered in menus.items():
        valid, effort = degree(offered)
        if valid:
            candidate.add(m)
        probes += effort
        for x, y in offered:
            for tag in x, y:
                first = owners.setdefault(tag, m)
                if first != m:
                    graph[m].add(first)
                    graph[first].add(m)
    todo, kept, groups = set(menus), set(), 0
    while todo:
        groups += 1
        start = todo.pop()
        stack, component = [start], {start}
        while stack:
            for joined in graph[stack.pop()]:
                if joined in todo:
                    todo.remove(joined)
                    component.add(joined)
                    stack.append(joined)
        if candidate & component:
            kept.update(component)
    return kept, candidate, probes, groups


def price(previous, grants, vectors, prune):
    """Rebuild this batch on current vectors, with or without the degree test."""
    retained = {}
    for m, old in previous.items():
        sale = {(a, b) for a, b in old if a not in grants and b not in grants}
        if len(sale) >= 2:
            retained[m] = sale
    gate = screen(retained) if prune else (set(retained), None, None, None)
    keep = gate[0]
    book = {}
    for m in sorted(keep):
        i, o, l, u = vectors[m]
        book[m] = quote(i, o, l, u, retained[m])
    return reservation(book, keep), gate, retained


def check_stage(chart, stage, menus, inherited, grants, board, reserved, purchases, observations):
    """Check the carried shortcut against restarting on the full inventory."""
    prior, stock = inherited
    data = {m: (*q.paid, q.lower, q.upper) for m, q in board.items()}
    if stage in SAMPLE and observations is not None:
        for r in range(4):
            for position in range(2):
                prune = (r+position) % 2 == 0
                start = thread_time_ns()
                result = price(prior if prune else stock, grants, data, prune)[0][1]
                duration = thread_time_ns()-start
                assert result == purchases
                observations.append([chart, stage, r, position, 'shape' if prune else 'all', duration])
    (admitted, selected), gate, retained = price(prior, grants, data, True)
    keep, core, probes, groups = gate
    assert retained == {m: q for m, q in menus.items() if m in prior}
    assert screen(menus)[:2] == (keep, core)
    assert all(possible(q) == (m in core) for m, q in menus.items())
    balanced = {m for m, z in board.items() if z.sides and all(z.sides)}
    assert balanced <= core <= keep <= prior.keys()
    assert admitted == reserved & keep and selected == purchases
    _, local = reservation(board, core)
    cells = sum(len(z.prices) for z in board.values())
    reduced = sum(len(board[m].prices) for m in keep)
    tied = {m for m, z in board.items() if z.leads}
    carry = {m: q for m, q in retained.items() if m in keep}
    return (carry, menus), [len(menus), sum(map(len, menus.values())), len(prior), sum(map(len, prior.values())),
                            len(retained), sum(map(len, retained.values())), groups, len(core), len(keep),
                            len(keep-core), cells, reduced, probes, len(tied), len(tied & keep), len(reserved),
                            len(admitted), len(balanced), len(selected), len(set(selected)-set(local)),
                            len(set(local)-set(selected))]


# The right ABCD -> ABC,D is shared as an upper and a lower. The first
# market can reserve it even though no crossed lead has a continuation.
FIRST, SECOND, ROOT = 'ABC', 'ABCD', 'ABCDXY'
FIXED = {
    ROOT: (SECOND, 'ABCDX', 'ABCDY', 'ABCX', FIRST),
    SECOND: ('AC',), 'DXY': ('D', 'X'),
}
OPS = {1: (FIRST, 'B'), 2: (FIRST, 'C'), 3: (SECOND, FIRST), 4: ('ABCX', FIRST),
       5: (SECOND, 'A'), 6: (SECOND, 'B'), 7: ('ABCDX', SECOND), 8: ('ABCDY', SECOND)}
DEALS = {'7': {(1, 3), (2, 4)}, 'f': {(3, 7), (5, 8), (6, 7)}}


@cache
def trees(paid, m=ROOT):
    if len(m) == 1:
        return frozenset({m})
    alternatives = list(FIXED.get(m, (m[0],)))
    alternatives.extend(OPS[x][1] for x in paid if OPS[x][0] == m)
    results = set()
    for l in alternatives:
        for a, b in product(trees(paid, l), trees(paid, other(m, l))):
            term = '('+','.join(sorted((a, b)))+')'
            assert term not in results
            results.add(term)
    return frozenset(results)


def obstruct():
    for paid in ((), (1,)):
        original = trees(paid)

        def gain(*ops):
            enlarged = trees(tuple(sorted((*paid, *ops))))
            assert original <= enlarged
            return len(enlarged-original)

        live = {k: {q for q in values if not set(q).intersection(paid)} for k, values in DEALS.items()}
        live = {m: q for m, q in live.items() if len(q) >= 2}
        models = {}
        for m, offers in live.items():
            inside = trees(paid, {'7': FIRST, 'f': SECOND}[m])
            through = sum(any(t in tree for t in inside) for tree in original)
            outside, remainder = divmod(through, len(inside))
            assert not remainder and outside
            lower = {x: (gain(x)//outside,) for x, _ in offers}
            upper = {y: (gain(y)//len(inside),) for _, y in offers}
            model = quote((len(inside),), (outside,), lower, upper, offers)
            for pair, value in model.prices.items():
                assert value == gain(*pair)
            for (j, second), value in model.joint.items():
                assert value == gain(*model.leads[j], *second)
            models[m] = model
        reserved, selected = reservation(models, live)
        kept, local, _, _ = screen(live)
        assert local == {'f'} and kept == set(live)
        assert reservation(models, kept) == (reserved, selected)
        _, wrong = reservation(models, local)
        costs = [models[m].prices[models[m].leads[0]] if m in models else 0 for m in ('7', 'f')]
        if not paid:
            assert costs == [4, 3] and reserved == {'7'} and not selected and len(wrong) == 1
        else:
            assert reserved == {'f'} and len(selected) == 1 and selected == wrong
        yield ['after' if paid else 'before', len(original), *costs, len(kept), len(local),
               next(iter(reserved)), len(selected), len(wrong), wrong[0][-1]]


def fixtures(work, check):
    emit(work/'reply-degree.tsv', 'side graphs accept reject'.split(), inventory(), check)
    emit(work/'reply-conflict.tsv',
         'stage paid child_price parent_price retained with_shape reserved purchases local_only quote'.split(),
         obstruct(), check)


def clocks(work, check, samples, compared):
    from b29_reply_verify import rows
    path = work/'reply-shape-costs.tsv'
    if check:
        samples = [list(r.values()) for r in rows(path)]
    it = iter(samples)
    for chart, stage, *_ in compared:
        if stage not in SAMPLE:
            continue
        for r in range(4):
            for position in range(2):
                c, s, j, k, method, cost = next(it)
                assert (c, s, int(j), int(k)) == (chart, stage, r, position)
                assert method == ('shape' if (r+position) % 2 == 0 else 'all') and int(cost) > 0
    assert next(it, None) is None
    emit(path, CLOCK, samples, check)
