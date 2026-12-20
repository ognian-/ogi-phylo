"""Small independent check of a forced hierarchy. No site retirement or Fitch profiles."""

from collections import Counter
from functools import cache
from itertools import product
from math import prod


def verify(rows, required):
    ref, *labels = rows
    assert ref == "__UA__"
    whole = (1 << len(labels)) - 1
    clusters = set(required) | {whole} | {1 << j for j in range(len(labels))}
    children = {}
    for s in clusters - {whole}:
        parent = min((t for t in clusters if t != s and t & s == s), key=int.bit_count)
        children.setdefault(parent, []).append(s)
    for s, parts in children.items():
        assert sum(parts) == s and len(parts) >= 2
        parts.sort()

    # Each new terminal can be inserted once on each edge or above the root.
    def insert(t, new):
        yield (t, new)
        if isinstance(t, tuple):
            left, right = t
            for u in insert(left, new):
                yield (u, right)
            for u in insert(right, new):
                yield (left, u)

    def trees(s):
        if s not in children:
            yield s.bit_length() - 1
            return
        layer = [0]
        for new in range(1, len(children[s])):
            layer = [u for old in layer for u in insert(old, new)]

        def expand(shape, parts):
            if isinstance(shape, int):
                return parts[shape]
            return (expand(shape[0], parts), expand(shape[1], parts))

        for parts in product(*(trees(t) for t in children[s])):
            for shape in layer:
                yield expand(shape, parts)

    # Collapse only byte-identical complete site columns including the UA.
    cols = Counter(zip(*rows.values()))
    alphabet = "ACGT"
    charge = [(alphabet.index(col[0]), weight) for col, weight in cols.items()]

    @cache
    def sankoff(t):
        if isinstance(t, int):
            return [tuple(int(x != col[t + 1]) for x in alphabet) for col in cols]
        result = []
        for a, b in zip(sankoff(t[0]), sankoff(t[1])):
            costs = [x + y for x, y in zip(a, b)]
            result.append(tuple(min(costs[i] + int(i != j) for i in range(4)) for j in range(4)))
        return result

    # A sorted list of nontrivial descendant masks identifies a named rooted tree.
    def key(t):
        parts = []

        def visit(t):
            if isinstance(t, int):
                return 1 << t
            a, b = map(visit, t)
            assert not a & b
            parts.append(a | b)
            return a | b

        assert visit(t) == whole and len(parts) == len(labels) - 1
        return tuple(sorted(parts))

    totals = {}
    for tree in trees(whole):
        masks = key(tree)
        assert masks not in totals and set(required) <= set(masks)
        totals[masks] = sum(w * cost[a] for (a, w), cost in zip(charge, sankoff(tree)))
    expected = prod(prod(range(1, 2 * len(ch) - 2, 2)) for ch in children.values())
    assert len(totals) == expected
    best = min(totals.values())
    return Counter(totals.values()), sorted(k for k, v in totals.items() if v == best)
