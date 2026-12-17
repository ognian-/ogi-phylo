"""Audit fiber cuts by exhaustive exact Steiner costs on small products."""

from collections import Counter

from construct_records import require
from cursors_cover_overlap import exact
from repairs_triple_check import partitions
from response_proof import center_bonus
from stitches_triple_audit import blocked


def audit(shape, parts):
    terms = [partitions(shape, p) for p in parts]
    costs = {}
    for factors in [(1, 1, 1), (3, 2, 2)]:
        mult = tuple(
            sum(w for p, w in zip(parts, factors, strict=True) if i in p)
            for i in range(len(shape))
        )
        costs[factors] = exact(shape, mult)
    result = Counter()
    for mask in range(1, len(costs[(1, 1, 1)])):
        subset = [i for i in range(len(terms[0][0])) if mask & (1 << i)]
        labels = [[l[i] for i in subset] for l, _ in terms]
        k = blocked(*labels)
        result["checked"] += 1
        if not k:
            continue
        require(k == blocked(labels[0], labels[2], labels[1]), "order dependence")
        factors = (1, 1, 1) if k == 2 else (3, 2, 2)
        bonus = 2 if k == 2 else 2 * k
        charges = [
            t[sum(1 << i for i in set(obs))]
            for obs, (_, t) in zip(labels, terms, strict=True)
        ]
        claim = sum(w * v for w, v in zip(factors, charges, strict=True)) + bonus
        actual = costs[factors][mask]
        require(claim <= actual, "overstatement")
        result["positive"] += 1
        result["tight"] += int(claim == actual)
        result["weighted"] += int(k > 2)
        result["unavailable_disjoint"] += int(not center_bonus(*labels))
        result["invalid_if_unweighted"] += int(
            k > 2 and sum(charges) + k > costs[(1, 1, 1)][mask]
        )
    print(shape, parts, result, flush=True)
    return result


if __name__ == "__main__":
    total = Counter()
    for dims, parts in [
        ((4, 2, 2), ((0,), (1,), (2,))),
        ((3, 2, 2), ((0,), (1,), (2,))),
        ((2, 2, 2, 2), ((0, 1), (0, 2), (0, 3))),
        ((2, 2, 2, 2), ((0, 1), (1, 2), (0, 3))),
    ]:
        total += audit(dims, parts)
    print(total)
    require(
        min(total[k] for k in ("positive", "tight", "weighted", "unavailable_disjoint"))
        > 0,
        "controls",
    )
