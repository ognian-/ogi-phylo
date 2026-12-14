"""Small fixed-UA parsimony controls. Polynomials use integer coefficients, constant term first."""

from itertools import combinations, product
from math import inf


def score(tree, observations):
    """Four-state unit Sankoff on a fixed topology, including the edge to reference state 0."""

    def inside(node):
        if isinstance(node, int):
            return tuple(0 if observations[node] == a else inf for a in range(4))
        children = [inside(child) for child in node]
        return tuple(
            sum(min(cost + (a != b) for b, cost in enumerate(row)) for row in children)
            for a in range(4)
        )

    best = min(cost + (a != 0) for a, cost in enumerate(inside(tree)))
    assert type(best) is int
    return best


def menu(n, supports):
    """One direct choice below UA. For each requested pair choose a cherry or two singleton leaves."""
    trees = []
    for support in supports:
        children = []
        for i in range(n):
            pair = (2 * i, 2 * i + 1)
            children.extend([pair] if i in support else pair)
        trees.append(tuple(children))
    deltas = []
    for i in range(n):
        observed = [int(j // 2 == i) for j in range(2 * n)]
        costs = [score(tree, observed) for tree in trees]
        assert min(costs) == 1
        assert costs == [1 if i in support else 2 for support in supports]
        deltas.append(tuple(c - 1 for c in costs))
    return deltas


def total(deltas, weights):
    return min(
        sum(w * (1 + c) for w, c in zip(weights, column, strict=True))
        for column in zip(*deltas, strict=True)
    )


def moment(deltas, indices):
    """The coefficient of t^k counts options with total excess k on these rows."""
    counts = [0] * (len(indices) + 1)
    for column in zip(*(deltas[i] for i in indices), strict=True):
        counts[sum(column)] += 1
    return tuple(counts)


def tensor(deltas, order):
    return tuple(
        moment(deltas, indices) for indices in product(range(len(deltas)), repeat=order)
    )


def lift_gram(deltas, ordered):
    """Compute (H F^T)^T (H F^T), retaining all singleton columns, by polynomial convolution."""
    rows = range(len(deltas))
    pairs = product(rows, repeat=2) if ordered else combinations(rows, 2)
    result = {(k, l): [0] * 7 for k, l in product(rows, repeat=2)}
    for i, j in pairs:
        triple = [moment(deltas, (i, j, k)) for k in rows]
        for (k, l), coefficients in result.items():
            for a, p in enumerate(triple[k]):
                for b, q in enumerate(triple[l]):
                    coefficients[a + b] += p * q
    return result


def supports(words):
    """Use one-based pattern numbers in the fixture descriptions."""
    return [{int(v) - 1 for v in column} for column in words]


def three_patterns():
    a = menu(3, supports(["13", "12", "23", ""]))
    b = menu(3, supports(["1", "2", "3", "123"]))
    assert tensor(a, 2) == tensor(b, 2)
    assert moment(a, (0, 0)) == (2, 0, 2)
    assert moment(a, (0, 1)) == (1, 2, 1)
    assert moment(a, (0, 1, 2)) == (0, 3, 0, 1)
    assert moment(b, (0, 1, 2)) == (1, 0, 3, 0)
    assert [total(x, [1] * 3) for x in (a, b)] == [4, 3]
    print("Three patterns: equal FF^T, different triple, TOTAL 4 vs 3")


def matched_degrees():
    a = menu(6, supports(["123", "145", "246", "356"]))
    b = menu(6, supports(["124", "135", "236", "456"]))
    for d in (a, b):
        assert all(row.count(0) == 2 for row in d)
        assert all(col.count(0) == 3 for col in zip(*d, strict=True))
    assert tensor(a, 2) == tensor(b, 2)
    assert tensor(list(zip(*a)), 2) == tensor(list(zip(*b)), 2)
    for ordered in (True, False):
        assert lift_gram(a, ordered) == lift_gram(b, ordered)
    assert moment(a, (0, 1, 2)) == (1, 0, 3, 0)
    assert moment(b, (0, 1, 2)) == (0, 3, 0, 1)
    assert [total(x, [2, 2, 2, 1, 1, 1]) for x in (a, b)] == [12, 13]
    print(
        "Six patterns: equal degrees, FF^T, F^TF and lifted singleton Gram, TOTAL 12 vs 13"
    )


def parity():
    def columns(parity_bit):
        return [
            {2 * j + bit for j, bit in enumerate(word)}
            for word in product((0, 1), repeat=4)
            if sum(word) % 2 == parity_bit
        ]

    a, b = [menu(8, columns(bit)) for bit in (0, 1)]
    for k in (1, 2, 3):
        assert tensor(a, k) == tensor(b, k)
    assert moment(a, (0, 2, 4, 6)) == (1, 0, 6, 0, 1)
    assert moment(b, (0, 2, 4, 6)) == (0, 4, 0, 4, 0)
    assert [total(x, [2, 1] * 4) for x in (a, b)] == [16, 17]
    print(
        "Eight patterns: equal moments through order three, different fourth, TOTAL 16 vs 17"
    )


def coupled_switches():
    def side(start, bit):
        a, b, c, d = range(start, start + 4)
        return ((a, b), c, d) if bit else (a, b, (c, d))

    observations = ["001100111", "001111001"]
    costs = {}
    for x, y in product((0, 1), repeat=2):
        tree = (side(0, x), side(4, y), 8)
        costs[x, y] = tuple(score(tree, list(map(int, row))) for row in observations)
        assert costs[x, y] == (3 + (x != y), 3 + (x == y))
    for decision, value in product((0, 1), repeat=2):
        compatible = [row for key, row in costs.items() if key[decision] == value]
        assert [min(r[i] for r in compatible) for i in (0, 1)] == [3, 3]
    assert min(map(sum, costs.values())) == 7
    print(
        "Two switches: all feasible one-decision gaps zero, independent 6, coherent 7"
    )


if __name__ == "__main__":
    if not __debug__:
        raise RuntimeError("Run with assertions enabled")
    three_patterns()
    matched_degrees()
    parity()
    coupled_switches()
