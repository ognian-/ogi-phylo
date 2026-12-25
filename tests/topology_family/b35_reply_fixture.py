"""A binary clade grammar where a second-round winner was previously untied."""
from collections import defaultdict
from functools import cache

from b32_reply_quote import quote
from b32_reply_shape import reservation


FIELDS = 'stage rights trees first_inside next_lower ties_a ties_b winner gain'.split()


def fixture():
    # One state per clade. Each tag is a permission for one named split.
    rules = defaultdict(set)
    root = frozenset(range(14))
    a, b = frozenset(range(4)), frozenset(range(6))

    def split(c, left, tag=0):
        right = c-left
        assert left and right and not left-c
        rules[c].add((min(left, right, key=min), max(left, right, key=min), tag))

    def one(c):
        if len(c) > 1:
            left = frozenset([max(c)])
            split(c, left)
            one(c-left)
        return c

    def ways(c, amount):
        for i in sorted(c)[:amount]:
            left = frozenset([i])
            split(c, left)
            one(c-left)
        return c

    # Active A inside mass one. Each dormant lower alternative adds one.
    split(a, one(frozenset([1, 2, 3])))
    for i in (1, 2, 3):
        left = one(frozenset([0, i]))
        one(a-left)
        split(a, left, i)
    # B's paid branch avoids A. Only lower 7 directly uses A.
    one(frozenset([1, 2, 3, 5]))
    split(b, one(frozenset([0, 4])))
    one(b-a)
    split(b, a, 7)
    for i, amount in ((1, 3), (2, 2)):
        left = ways(frozenset([0, i, 4]), amount)
        one(b-left)
        split(b, left, 7+i)
    for clade, start, base, weights in ((a, 6, 3, [1]*4), (b, 10, 9, [1, 1, 4, 6])):
        for j, mass in enumerate(weights):
            parent = clade | {start+j}
            split(root, parent)
            split(parent, clade, base+j if j else 0)
            if clade == a:
                one(root-parent)
            else:
                ways(root-parent, mass)

    @cache
    def inside(c, grants):
        if len(c) == 1:
            return 1
        assert rules[c]
        return sum(inside(x, grants)*inside(y, grants) for x, y, tag in rules[c] if not tag or tag in grants)

    @cache
    def enumerate_trees(c):
        if len(c) == 1:
            return [(min(c), frozenset())]
        trees = []
        for x, y, tag in rules[c]:
            for left, labels in enumerate_trees(x):
                for right, other in enumerate_trees(y):
                    trees.append(((left, right), labels | other | ({tag} if tag else set())))
        return trees

    universe = enumerate_trees(root)
    assert len(universe) == len({t for t, _ in universe}) == 136

    def count(grants):
        n = sum(q <= grants for _, q in universe)
        assert inside(root, grants) == n
        return n

    def verify(z, rights):
        total = count(rights)
        for (x, y), price in z.prices.items():
            assert count(rights | {x, y})-total == price
        for (side, q), gain in z.joint.items():
            assert count(rights | set(z.leads[side]) | set(q))-total == gain

    def menu_b(first):
        return quote((1,), (1,), {7:(first,), 8:(3,), 9:(2,)}, {10:(1,), 11:(4,), 12:(6,)},
                     {(7, 10), (8, 11), (9, 12)})

    z = quote((1,), (1,), {1:(1,), 2:(1,), 3:(1,)}, {4:(1,), 5:(1,), 6:(1,)},
              {(1, 4), (2, 5), (3, 6)})
    none = frozenset()
    old = menu_b(inside(a, none))
    verify(z, none)
    verify(old, none)
    _, picks = reservation({'a': z, 'b': old}, {'a', 'b'})
    assert picks == [('a', 1, 4, 2, 5, 8)] and not old.ties
    granted = frozenset(picks[0][1:5])
    new = menu_b(inside(a, granted))
    verify(new, granted)
    _, follow = reservation({'b': new}, {'b'})
    assert follow == [('b', 8, 11, 9, 12, 65)]
    paid = granted | set(follow[0][1:5])
    assert [count(r) for r in (none, granted, paid)] == [2, 10, 75]
    return [['start', 0, 2, 1, 1, len(z.ties), 0, 'a', 8],
            ['after_a', 4, 10, 3, 3, 0, len(new.ties), 'b', 65],
            ['after_b', 8, 75, 3, 3, 0, 0, '-', 0]]
