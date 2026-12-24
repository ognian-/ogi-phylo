"""Small independent correctness controls for the relaxed response and quartet proof."""
from itertools import product, combinations

from a13_response_junction import Fitch
from independent import hierarchy
from optimal import check
from u29_oracle import catalogue
from u29_region import nodes, soft
from u29_return import audit, conflict, forced


def literal(t, col):
    """Sankoff with a fixed reference. Also accepts ambiguous leaf masks."""
    alphabet = (1, 2, 4, 8)

    def visit(k):
        if len(k) == 1:
            return tuple(int(not s & col[k[0].bit_length()]) for s in alphabet)
        a, b = visit(k[1]), visit(k[2])
        internal = tuple(u+v for u, v in zip(a, b, strict=True))
        best = min(internal)
        return tuple(min(x, best+1) for x in internal)

    return min(d for d, s in zip(visit(t), alphabet, strict=True) if s & col[0])


def stars():
    # Simultaneously compare every outside base on four ambiguous inputs.
    groups = list(product((1, 2, 3, 5, 6, 8, 15), repeat=4))
    f = Fitch([(1, *x) for x in groups])
    msg, bill = soft(f, list(f.leaves.values())[1:])
    trees = list(catalogue(4))
    outside = [sum(min(literal(t, (c, *x)) for t in trees) for x in groups)
               for c in (1, 2, 4, 8)]
    check(outside == [bill+f.join(msg, c*f.ones)[1] for c in (1, 2, 4, 8)], "ambiguous star")
    return len(groups)*4


def quartet():
    # Include both an internal and a reference-facing unresolved vertex.
    cols = list(product((1, 2), repeat=6)) + [
        (1, 2, 4, 1, 2, 4), (2, 4, 4, 2, 1, 1), (2, 4, 1, 2, 4, 1), (4, 1, 2, 4, 2, 1)]
    trees = list(catalogue(5))
    scores = [[literal(t, col) for t in trees] for col in cols]
    count = hits = 0
    for need in ([31], [3, 31], [7, 31], [15, 31], [3, 15, 31], [3, 12, 31]):
        parts = hierarchy(5, need)
        keep = [j for j, t in enumerate(trees) if set(need) <= {k[0] for k in nodes(t)}]
        reports = [forced(parts, col) for col in cols]
        for j, (cost, _) in enumerate(reports):
            check(cost == min(scores[j][k] for k in keep), "wrong star response")
        for i, j in combinations(range(len(cols)), 2):
            x, y = reports[i], reports[j]
            span = conflict(x[1], y[1])
            lower = x[0]+y[0]+int(bool(span))
            check(lower <= min(scores[i][k]+scores[j][k] for k in keep), "false quartet price")
            count += 1
            if span:
                if hits < 20:
                    v, four = span
                    audit(parts, cols[i], v, four, x[0], 1)
                    audit(parts, cols[j], v, four, y[0], 0)
                    try:
                        audit(parts, cols[i], v, four, x[0], 0)
                    except AssertionError:
                        pass
                    else:
                        raise AssertionError("altered quartet accepted")
                hits += 1
    check(hits > 20, "no conflicts exercised")
    return count, hits


if __name__ == "__main__":
    print("ambiguous stars", stars(), "site pairs and conflicts", *quartet())
