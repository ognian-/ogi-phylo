"""Small exhaustive coverage tests independent of all proposal files."""
from collections import Counter
from itertools import product
from types import SimpleNamespace
from a19_repack import check
from a20_guards import rejects
from a22_search import Bounded, HALF, BUDGET, first, partition
from a22_signed import pack, product as intersect


def fits(cell, x):
    return cell[0] <= x and not cell[1] & x


def exercise(order, feasible):
    # The clades are disjoint cherries, with a spare leaf. Every assignment
    # to the cherries is realizable. Choose the paid subset independently.
    b = Bounded.__new__(Bounded)
    b.bank = SimpleNamespace(proof=SimpleNamespace(n=2*len(order)+1))
    b.calls, b.pivots = Counter(), 0

    def trial(k, source, kind, yes, no):
        b.pivots += 1
        strict = not any(fits((yes, no), x) for x in feasible)
        b.calls["strict"] += strict
        return strict, yes

    b.trial = trial
    state = (frozenset(), frozenset(), 1, 1)
    saved = b.search((1, 2, "0"), state, order)
    results = []
    for cap in (HALF, BUDGET):
        trials, _, _, active, tested = saved[cap]
        check(trials <= cap, "charge overflow")
        cover = list(partition(state, active, tested))
        check(all(sum(fits(c, x) for c in cover) == 1 for x in feasible), "lost or duplicate target")
        results.append(cover)
    return results


def main():
    order = [3 << (2*i) for i in range(10)]
    all_sets = [frozenset(x for x, bit in zip(order, bits) if bit) for bits in product((0, 1), repeat=10)]
    for feasible in (all_sets, [], all_sets[1:], [x for x in all_sets if len(x) >= 3],
                     [x for x in all_sets if any(i in x for i in order[::2])]):
        a, b = exercise(order, feasible), exercise(order[::-1], feasible)
        for left, right in zip(a, b, strict=True):
            meet = [(la | ra, lb | rb) for la, lb in left for ra, rb in right]
            signed = intersect(pack(left), pack(right))
            for x in all_sets:
                matches = sum(fits(c, x) for c in meet)
                check(matches <= 1 and (x not in feasible or matches == 1), "invalid intersection")
                check(sum(v for c, v in signed.items() if fits(c, x)) == matches, "wrong signed sum")
    # A missing or strengthened branch must interrupt a telescoping run.
    full = list(partition((frozenset(), frozenset()), order, {}))
    check(len(pack(full)) == 2, "expected a telescoping run")
    for changed in (full[:3]+full[4:], full[:3]+[(full[3][0] | {order[-1]}, full[3][1])]+full[4:]):
        compressed = pack(changed)
        for x in all_sets:
            check(sum(fits(c, x) for c in changed) == sum(v for c, v in compressed.items() if fits(c, x)),
                  "invalid compression across a gap")
    k = (9, 3, "0.1")
    root = {k: (frozenset({3}), frozenset({12}), 10, 4)}
    rejects(lambda: first({(9, 3, "0.1.0"): (frozenset({3}), frozenset(), 1, 2)}, root), "lost ban")
    rejects(lambda: list(partition(root[k], (48,), {48: {3}})), "lost first clade")
    # Retain exactly one original cover when a search never obtained a proof.
    check(list(partition(root[k], None, {})) == [root[k][:2]], "unsafe fallback")
    print("Validated both query caps and 10,240 signed intersections")


if __name__ == "__main__":
    main()
