"""Small exhaustive controls for context splicing and restricted circuit expansion."""

from itertools import combinations
from random import Random

from d1_contacts import Menu
from d1_frontier import subsets
from d1_tests import fixture, parses
from d2_circuit import compile_panel
from d2_frozen import contexts, local
from d2_frozen_pilot import restrict
from d2_frozen_rank import combine
from d2_frozen_replay import Builder
from lift_controls import score
from paired_clades import Union


def nested():
    u = Union()
    names = [bytes([97 + i]) for i in range(7)]
    u.identity = b"ref", b"AA", bytes([1, 1]), names
    u.ranks = {n: i for i, n in enumerate(names)}
    for i, n in enumerate(names):
        u.leaves[i] = n
        u.states[i] = {0: 2} if i < 2 else {1: 2} if i in (4, 5) else {}
        u.cover[i] = (i,)
        u.by_cover[(i,)].add(i)

    def partition(*children):
        node = len(u.cover)
        k = sorted(children, key=u.cover.get)
        parts = tuple(u.cover[c] for c in k)
        u.cover[node] = tuple(sorted(i for t in parts for i in t))
        u.by_cover[u.cover[node]].add(node)
        u.groups[node] = [{c} for c in k]
        u.partitions[node] = parts
        u.states[node] = {}
        return node

    a = partition(0, 1, 2)
    partition(partition(0, 1), 2)
    retained = partition(a, 3)
    outer = partition(retained, 4, 5)
    partition(retained, partition(4, 5))
    u.roots.add(partition(outer, 6))
    menu = Menu(u)
    assert len(menu.contact) == 2
    roots, _ = local(menu, range(2))
    rows, plans = contexts(menu, roots)
    assert not rows[0]["compatible"] and len(rows[0]["reattach"]) == 1
    assembly = Builder(menu, plans)
    total, ua, tree = assembly.assemble(rows[0]["root"], rows[0]["reattach"][0])
    assert (total, ua, tree[1]) == (2, 0, (0, 1))


def compare(columns):
    menu = fixture(columns)
    legal = list(parses(menu, menu.tops[0]))
    costs = {s: sum(score(tree, x) for x in columns) for s, tree in legal}
    all_ids = tuple(range(len(menu.contact)))
    paid = range(len(menu.ref))
    model = compile_panel(menu, paid, degree=4)
    terms = list(combinations(all_ids, 3)) + [all_ids]
    got = restrict(model, terms, all_ids)[0]
    for term in terms:
        assert got[term] == [
            max(0, costs[()] - costs.get(term, 10**6)),
            int(term in costs),
        ]
    for cap in (1, 2):
        roots, _ = local(menu, paid, cap)
        prices = roots[0][1]
        for s in subsets(all_ids):
            if len(s) <= cap:
                assert min(prices[t][0] for t in subsets(s) if t in prices) == min(
                    costs[t] for t in subsets(s) if t in costs
                )
        rows, plans = contexts(menu, roots)
        builder = Builder(menu, plans)
        best, picks, _ = combine(rows, True, cap == 2)
        for s, gain in best.items():
            total, _, trace = builder.assemble(*picks[s])
            assert trace[1] == s and costs[s] == total == costs[()] - gain


if __name__ == "__main__":
    nested()
    rng = Random(3191)
    for i in range(48):
        abc = 2 + (i % 3)
        column = [rng.randrange(abc) for _ in range(12)]
        compare([column, column, [rng.randrange(abc) for _ in range(12)]])
    print("nested replacement plus 48 exact small circuits and root profiles passed")
