"""Small independent Sankoff and unpruned exhaustive oracles for the opening frontier."""

from collections import Counter
from contextlib import redirect_stdout
from io import StringIO
from itertools import product
from random import Random

from d1_contacts import Chart, Menu
from d1_frontier import affordable, degrees, frontier, reduce_pool, stabilize, subsets
from d1_grade import effects, value
from lift_controls import score
from paired_clades import Union, join


def fixture(columns):
    """Three live slots, four missing contacts, one internal physical alias.

    Extra fragment roots can be reached only by paying the marked adjacency.
    Leaf IDs label observations, including distinct tips with equal sequences.
    """
    u = Union()
    names = [str(v).encode() for v in range(12)]
    u.identity = b"ref", b"A" * len(columns), bytes([1] * len(columns)), names
    u.ranks = {n: i for i, n in enumerate(names)}
    for v, n in enumerate(names):
        u.leaves[v] = n
        u.states[v] = {i: 1 << col[v] for i, col in enumerate(columns) if col[v]}
        u.cover[v] = (v,)
        u.by_cover[(v,)].add(v)

    def partition(*children):
        node = len(u.cover)
        children = sorted(children, key=u.cover.get)
        parts = tuple(u.cover[c] for c in children)
        u.cover[node] = tuple(sorted(i for part in parts for i in part))
        u.by_cover[u.cover[node]].add(node)
        u.partitions[node] = parts
        u.groups[node] = [{c} for c in children]
        u.states[node] = {}
        return node

    old = []
    for i in range(3):
        a, b, c, d = range(i * 4, i * 4 + 4)
        ab = partition(a, b)
        cd = partition(c, d)
        old.append(partition(a, b, cd))
        partition(ab, c, d)
        if i == 0:
            partition(ab, cd)
            alias = partition(ab, c, d)
            u.states[alias] = {0: 2}
    u.roots.add(partition(*old))
    menu = Menu(u)
    assert len(menu.contact) == 4
    assert sum(len(a) * len(b) for *_, a, b in menu.catalog()) == 5
    return menu


def parses(menu, p):
    if p not in menu.slots:
        yield (), p
        return
    pools = []
    for slot in menu.slots[p]:
        pool = []
        for c, mark in slot:
            for used, body in parses(menu, c):
                pool.append(((*used, mark) if mark is not None else used, body))
        pools.append(pool)
    for choices in product(*pools):
        yield (
            tuple(sorted(i for uses, _ in choices for i in uses)),
            tuple(t for _, t in choices),
        )


def compare(columns):
    menu = fixture(columns)
    legal = list(parses(menu, menu.tops[0]))
    assert len(legal) == 12
    actual = {used: [score(body, col) for col in columns] for used, body in legal}
    assert len(actual) == len(legal)
    rights = tuple(range(len(menu.contact)))
    for k in range(1, 5):
        with redirect_stdout(StringIO()):
            scores, _ = frontier(menu, k)
        for enabled in subsets(rights):
            if len(enabled) <= k:
                truth = min(sum(actual[s]) for s in subsets(enabled) if s in actual)
                assert value(scores, enabled) == truth
                # A nonempty root entry must strictly beat every smaller menu.
                strict = all(
                    value(scores, t) > truth for t in subsets(enabled) if t != enabled
                )
                assert strict == (enabled in scores)
    for paid in ((), (0,), tuple(range(len(columns)))):
        chart = Chart(menu, paid)
        initial = chart.minimum()
        visited = set()

        def visit(chart=chart, visited=visited, paid=paid):
            enabled = tuple(i for i in rights if i not in chart.blocked)
            visited.add(enabled)
            cost, trace = chart.minimum()
            candidates = {
                s: sum(actual[s][i] for i in paid)
                for s in subsets(enabled)
                if s in actual
            }
            assert candidates[trace[1]] == cost
            assert min((q, len(s)) for s, q in candidates.items()) == (
                cost,
                len(trace[1]),
            )
            for mark in enabled:
                if tuple(i for i in enabled if i != mark) not in visited:
                    chart.with_deleted(mark, visit)

        visit()
        assert len(visited) == 16 and chart.minimum() == initial
    return scores


def projection(rng):
    # Synthetic replies deliberately include multiallelic masks and unequal
    # positive site weights. Exhaust all exterior states and all enabled menus.
    count = 0
    for _ in range(24):
        ref = (1, 2)
        weights = {0: rng.randint(1, 4), 1: rng.randint(1, 4)}
        pools = []
        for j in range(5):
            options = []
            for mark in ((), (j,)):
                masks = (1 if j < 3 else rng.randint(1, 15), rng.randint(1, 15))
                row = tuple((s, b) for s, b in enumerate(masks) if b != ref[s])
                options.append((row, mark, rng.randint(0, 5)))
            pools.append(options)

        def replies(slots, ref=ref, weights=weights):
            prices = {}
            for picks in product(*slots):
                key = tuple(i for _, marks, _ in picks for i in marks)
                m, c, *_ = join([(r, q) for r, _, q in picks], ref, weights)
                prices[key] = dict(m), c
            for parent in product((1, 2, 4, 8), repeat=2):
                response = {
                    u: q
                    + sum(
                        weights[s]
                        for s, b in enumerate(parent)
                        if not b & r.get(s, ref[s])
                    )
                    for u, (r, q) in prices.items()
                }
                for enabled in subsets(tuple(range(5))):
                    yield value(response, enabled)

        reduced = stabilize([reduce_pool(p, ref, weights) for p in pools], ref, weights)
        expected = list(replies(pools))
        assert list(replies(reduced)) == expected
        count += len(expected)
    return count


def small_products():
    """Compare truncated coefficients and emitted tuples, including multiplicity."""
    rng = Random(87)
    samples = [[], [[]], [[((), (), 0)], []]]
    for _ in range(160):
        samples.append(
            [
                [
                    ((), tuple(range(rng.randrange(6))), rng.randrange(2))
                    for _ in range(rng.randrange(1, 5))
                ]
                for _ in range(rng.randrange(1, 7))
            ]
        )
    for pools in samples:
        for k in range(5):
            expected = Counter()
            counts = [0] * (k + 1)
            for t in product(*pools):
                d = sum(len(s) for _, s, _ in t)
                if d <= k:
                    expected[t] += 1
                    counts[d] += 1
            assert degrees(pools, k) == counts
            assert Counter(affordable(pools, k)) == expected
    wide = [[((), (), 0), ((), (i,), 0)] for i in range(1200)]
    assert degrees(wide, 1) == [1, 1200]
    assert sum(1 for _ in affordable(wide, 1)) == 1201
    print(
        len(samples) * 5,
        "degree-truncated products agree with full iteration and wide case passed",
    )


def main():
    small_products()
    scores = compare([[1, 1, 0, 0] * 3])
    assert scores[()] == 4 and Counter(scores.values()) == {3: 2, 4: 1}
    winners = effects(scores, 4, 3)[2]["flat_proper"]
    assert len(winners) == 2
    print(
        "12 parses, 4 contacts, 5 physical realizations of individual contacts, flat-pair triples",
        winners,
    )
    rng = Random(107)
    for _ in range(32):
        cols = [[rng.randrange(4) for _ in range(12)] for _ in range(4)]
        compare([*cols, cols[0]])
    print(
        "33 menus, every enabled set through 4, every paid panel checked against four-state Sankoff"
    )
    print(projection(rng), "projection checks against the unpruned product")


if __name__ == "__main__":
    main()
