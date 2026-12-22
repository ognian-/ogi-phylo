"""A four-event obstruction invisible on every triple, and a repeated charge."""
from itertools import combinations, product
from types import SimpleNamespace
from a19_repack import check, crosses
from a20_crossprice import Atlas
from a20_guards import rejects
from a21_integral import DEN, price, relief, split_box
from a21_leaf import leaves
from a21_support import Supports, debit, inequality, prove


def toy(double):
    # Four clades share a tip, hence two distinct choices cross. All
    # neighbors have option D, which the center cannot take.
    bit = {3: 1, 5: 2, 9: 4, 17: 8}
    a = Atlas.__new__(Atlas)
    a.b = SimpleNamespace(rows=[(((k, 1),), 0) for k in range(4)],
                          rule=lambda m: sum(v for x, v in bit.items() if crosses(x, m)))
    a.masks = {v: x for x, v in bit.items()}
    a.groups = {0: [1, 2, 4], 1: [1, 2, 8], 2: [2, 4, 8], 3: [1, 4, 8]}
    if double:
        a.groups.update({i+1: [1 << i, 8] for i in range(3)})
    return a


def boxes():
    # A signed lower bound, a finite cap and a forced zero. Price all four
    # reduced-cost signs and compare against a literal minimum on the box.
    b = SimpleNamespace(base=600, copies={1: 2, 2: 1, 3: 1})
    box = {1: (1, 4), 2: (0, 3), 3: (0, 0)}
    rows = [(((1, 1), (2, 1)), 4), (((1, 2), (3, 1)), 3)]
    def points(d):
        return set(product(*(range(a, z+1) for a, z in d.values())))
    for a, b2 in product((0, DEN//3, DEN, 2*DEN, 7*DEN), repeat=2):
        weights = {i: w for i, w in enumerate((a, b2)) if w}
        expected = min(DEN*(600+2*x+y+z)+a*(4-x-y)+b2*(3-2*x-z) for x, y, z in points(box))
        check(expected == price(b, rows, box, weights) == relief(b, rows, box, weights), "affine price")
    rejects(lambda: relief(b, rows, box, {1: -1}), "negative multiplier")
    rejects(lambda: relief(b, rows, box, {2: DEN}), "foreign multiplier")
    for cut in (1, 2, 3):
        left, right = map(points, split_box(box, 1, cut))
        check(not left & right and left | right == points(box), "split loses an integer")
    for cut in (0, 4):
        rejects(lambda: split_box(box, 1, cut), "nonpartitioning branch")
    trace = [dict(branch="0", strict=0, split=1, through=2), dict(branch="0L", strict=1),
             dict(branch="0R", strict=1)]
    check(len(leaves(trace, box)) == 2, "wrong partition")
    rejects(lambda: leaves(trace[:-1], box), "missing sibling")


def main():
    boxes()
    c = SimpleNamespace(need=frozenset(), ban=frozenset(), drop=0)
    for double in (False, True):
        atlas = toy(double)
        s = Supports(atlas)
        d = 2 if double else 1
        spec = (0, d, (1, 2, 3))
        if not double:
            check(not s.search(c, {}, "triple"), "unexpected lower-order debit")
            for ids in combinations(atlas.groups, 3):
                check(set.intersection(*(set(atlas.groups[i]) for i in ids)), "lost triple")
        check(spec in s.search(c, {}, "wide"), "missing common-center cut")
        prove(atlas, c, spec)
        check(inequality(atlas, spec) == (((0, d), (1, 1), (2, 1), (3, 1)), d), "wrong multiplicity")
        rejects(lambda: prove(atlas, c, (0, d+1, spec[2])), "excessive debit")
        rejects(lambda: inequality(atlas, (0, d, (1, 1, 2))), "duplicate neighbor")
        for choice in (1, 2, 4, 8):
            slack = [int(choice not in x) for x in atlas.groups.values()]
            check(slack[0]*d+sum(slack[1:]) >= d, "lost feasible common choice")
    for sets in product(range(1, 8), repeat=4):
        direct = min(sum(not (m & bit) for m in sets) for bit in (1, 2, 4))
        check(debit(sets, 7) == direct, "wrong minimum debit")
    print("All triple restrictions, a four-event debit and 2401 direct support checks passed")


if __name__ == "__main__":
    main()
