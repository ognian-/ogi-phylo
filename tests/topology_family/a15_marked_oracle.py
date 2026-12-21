"""Small labelled unrooted trees for the marked-split and two-change bounds.

Run python3 -B tests/topology_family/a15_marked_oracle.py. No archives required.
"""

from collections import Counter
from functools import cache
from math import comb, prod
from random import Random


def check(ok, detail):
    if not ok:
        raise AssertionError(detail)


def f(n):
    return prod(range(1, 2 * n - 2, 2))


@cache
def trees(mask):
    """Root at the stem of a named set. Orient only the unordered child split."""
    if mask.bit_count() == 1:
        return (mask,)
    bit = mask & -mask
    others = mask ^ bit
    out = []
    right = others
    while right:
        for a in trees(mask ^ right):
            for b in trees(right):
                out.append((a, b))
        right = (right - 1) & others
    return tuple(out)


@cache
def sides(tree):
    if isinstance(tree, int):
        return tree, ()
    a, left = sides(tree[0])
    b, right = sides(tree[1])
    return a | b, left + right + (a | b,)


def orient(x, full):
    y = full ^ x
    return min((x, y), key=lambda m: (m.bit_count(), m))


def two_change_counts(n, shapes):
    """Literal two-state Sankoff for every nonconstant binary character.

    The outside is the highest terminal. Fix it at zero by symmetry.
    A message gives the minimum cost at each parent state, including
    the connecting edge. An edge to a leaf has cost 0 or 1 directly.
    """
    top = 1 << (n - 1)
    for ones in range(1, top):
        @cache
        def message(tree):
            if isinstance(tree, int):
                present = int(bool(tree & ones))
                return present, 1 - present
            p, q = message(tree[0])
            r, s = message(tree[1])
            return min(p + r, q + s + 1), min(q + s, p + r + 1)

        costs = Counter(message(t)[0] for t in shapes)
        message.cache_clear()
        a = ones.bit_count()
        b = n - a
        base = f(a) * f(b)
        one_or_two = costs[1] + costs[2]
        check(costs[1] == base, ("one change", n, ones, costs))
        check(one_or_two <= (2 * n - 1) * base, ("two-change bound", n, ones, costs))
        # For a,b >= 2 the side with two monochromatic pieces has one
        # unordered pair of such rooted clades. Its skeleton contributes
        # (2b-1)F(b) or (2a-1)F(a). Both descriptions apply exactly to
        # the three quartet gluings of two pieces per side.
        exact = base if min(a, b) == 1 else (2 * n - 5) * base
        check(one_or_two == exact, ("two-change equality", n, ones, costs, exact))
    return top - 1


def relaxed(n, weights, cap):
    """Independent coefficient extraction for the forest relaxation."""
    full = (1 << n) - 1
    bank = {}
    for x in sorted([*weights, full], key=int.bit_count):
        size = n - 1 if x == full else x.bit_count()
        terms = Counter({(0, 0): 1})
        for y, inner in bank.items():
            if x & y != y:
                continue
            delta = y.bit_count() - 1
            added = Counter()
            for (loss, degree), value in terms.items():
                if loss + delta > size - 2:
                    continue
                for marks, ways in inner.items():
                    if degree + marks <= cap:
                        added[loss + delta, degree + marks] += value * ways
            terms.update(added)
        polynomial = Counter()
        for (loss, degree), value in terms.items():
            stems = f(size - loss)
            if x == full:
                polynomial[degree] += stems * value
            else:
                for k in range(1, min(weights[x], cap - degree) + 1):
                    polynomial[degree + k] += stems * value * comb(weights[x], k)
        if x == full:
            return polynomial
        bank[x] = polynomial


def test_panel(n, displays, weights, cap=8):
    scores = Counter(sum(weights.get(s, 0) for s in tree) for tree in displays)
    truth = [sum(count * comb(v, degree) for v, count in scores.items()) for degree in range(cap + 1)]
    bound = relaxed(n, weights, cap)
    full = (1 << n) - 1
    check(truth[0] == f(n - 1), ("wrong unrooted count", n))
    check(truth[1] == sum(w * f(s.bit_count()) * f((full ^ s).bit_count()) for s, w in weights.items()),
          ("bad literal first moment", n, weights))
    # Even nested laminar marks may be selected both through the
    # correct nesting and as spurious siblings. Only a disjoint
    # antichain guarantees the relaxation is exact at every degree.
    disjoint = all(not (x & y) for x in weights for y in weights if x != y)
    for r, exact in enumerate(truth):
        check(bound[r] >= exact, ("underestimate", n, weights, r, exact, bound[r]))
        if disjoint or r < 2:
            check(bound[r] == exact, ("failed equality control", n, weights, r, exact, bound[r]))
    for k in range(1, max(scores) + 2):
        actual = sum(count for score, count in scores.items() if score >= k)
        upper = min(bound[r] // comb(k, r) for r in range(min(k, cap) + 1))
        check(actual <= upper, ("threshold underestimate", n, weights, k, actual, upper))
    return truth, int(disjoint), int(any(bound[r] > v for r, v in enumerate(truth)))


def main():
    rng = Random(20261222)
    tested = Counter()
    for n in range(3, 9):
        full = (1 << n) - 1
        shapes = trees((1 << (n - 1)) - 1)
        check(len(shapes) == f(n - 1), ("missing trees", n))
        tested["characters"] += two_change_counts(n, shapes)
        tested["trees"] += len(shapes)
        displays = [frozenset(orient(x, full) for x in sides(t)[1][:-1]) for t in shapes]
        check(len(set(displays)) == len(shapes) and all(len(d) == n - 3 for d in displays),
              ("wrong unrooted splits", n))
        universe = sorted(set.union(set(), *displays))
        # This second orientation includes balanced sides containing the
        # exterior leaf. All copies of a split keep the same orientation.
        reverse = {x: (full ^ x if 2 * x.bit_count() == n else x) for x in universe}
        flipped = [frozenset(reverse[x] for x in d) for d in displays]
        panels = [{}, dict.fromkeys(universe, 1)]
        if n % 2 == 0:
            panels.append({3 << i: 2 for i in range(0, n, 2) if 3 << i in universe})
        for _ in range(8):
            panels.append({x: rng.randrange(1, 8) for x in rng.choice(displays)})
            subset = rng.sample(universe, rng.randrange(len(universe) + 1))
            panels.append({x: rng.randrange(1, 8) for x in subset})
        for weights in panels:
            first, disjoint, strict = test_panel(n, displays, weights)
            second, disjoint2, strict2 = test_panel(n, flipped, {reverse[x]: w for x, w in weights.items()})
            check(first == second, ("tie orientation changed truth", n, weights))
            tested.update(panels=2, disjoint=disjoint + disjoint2, strict=strict + strict2)
    check(tested["strict"] > 0, "missing incompatible overcount control")
    print(dict(tested))


if __name__ == "__main__":
    main()
