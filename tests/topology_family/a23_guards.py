"""Small literal audit of every price-query prefix, including changing signed filters."""
from collections import Counter
from itertools import product
from types import SimpleNamespace
from a19_repack import check, masks
from a20_guards import rejects
from a22_guards import fits
from a22_search import Bounded
from a22_signed import pack, product as intersect
from a23_signed import prefix


def evaluate(indicator, x):
    return sum(c for cell, c in indicator.items() if fits(cell, x))


def trace(order, universe, feasible):
    q = Bounded.__new__(Bounded)
    q.bank = SimpleNamespace(proof=SimpleNamespace(n=2*len(order)+1))
    q.calls, q.pivots = Counter(), 0
    history = []

    def trial(k, source, kind, yes, no):
        allowed = [x for x in feasible if fits((yes,no), x)]
        implied = frozenset.intersection(*allowed) if allowed and yes else frozenset()
        q.pivots += 1
        q.calls["strict"] += not allowed
        history.append(dict(question=kind, strict=int(not allowed), present=masks(yes),
                            absent=masks(no), additions=masks(implied-yes)))
        return not allowed, implied | yes

    q.trial = trial
    source = (frozenset(), frozenset(), 1, 1)
    q.search((2,0,"0"), source, order)
    old = set(universe)
    filters = []
    for stop in range(len(history)+1):
        cells = prefix(source, order, history[:stop])
        indicator = pack(cells)
        live = set()
        for x in universe:
            m = sum(fits(c,x) for c in cells)
            check(m <= 1 and m == evaluate(indicator,x), "non-disjoint prefix")
            if m:
                live.add(x)
        check(feasible <= live <= old, "prefix lost a tree or introduced one")
        filters.append(indicator)
        old = live
    return filters


def main():
    order = [3 << (2*i) for i in range(8)]
    all_sets = {frozenset(x for x, bit in zip(order,bits) if bit) for bits in product((0,1), repeat=8)}
    cases = 0
    for target in (set(), all_sets, all_sets-{frozenset()}, {x for x in all_sets if len(x)>=4},
                   {x for x in all_sets if order[0] in x and not x.isdisjoint(order[3:])}):
        a,b = (trace(xs, all_sets, target) for xs in (order, order[::-1]))
        cap = min(len(a),len(b))-1
        for charge in range(cap+1):
            left, right = a[(charge+1)//2], b[charge//2]
            joint = intersect(left, right)
            for x in all_sets:
                seen = evaluate(left,x) * evaluate(right,x)
                check(seen == evaluate(joint,x) and (seen or x not in target), "lost signed target")
                cases += 1
    bad = [dict(question="first", present="3", absent="-", additions="-", strict=1)]
    rejects(lambda: prefix((frozenset(),frozenset()), order,bad),"unlicensed first")
    print("checked", cases, "literal joint queries")


if __name__ == "__main__":
    main()
