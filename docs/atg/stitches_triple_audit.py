"""Independent audit of split consistency on a shared central genotype."""

from collections import Counter

from flow_shape_check import require
from response_proof import _core_rank, _projection_parts


def blocked(a, b, c):
    """Return rank sum when every possible repeated center label fails."""
    p, ax = _core_rank(a, b, set())
    q, ay = _core_rank(a, c, set())
    if min(p, q) != 1:
        return 0
    _, bx = _core_rank(b, a, set())
    _, cy = _core_rank(c, a, set())
    for x in ax & ay:
        # Use a bipartite graph in the X fiber. Connected components
        # are the equality classes induced by the two tight projections.
        graph = {}
        for i, j, k in zip(a, b, c, strict=True):
            if i != x:
                continue
            graph.setdefault((0, j), set()).add((1, k))
            graph.setdefault((1, k), set()).add((0, j))
        n = m = 0
        while graph:
            stack = [next(iter(graph))]
            here = set()
            while stack:
                v = stack.pop()
                if v not in here:
                    here.add(v)
                    stack.extend(graph.pop(v))
            n += int(any(t == 0 and z in bx for t, z in here))
            m += int(any(t == 1 and z in cy for t, z in here))
        if min(n, m) > 1:
            return 0
    return p + q


def projection_fiber(obs, ref, weights, rows, terms, debit):
    require(len(terms) == 2 and debit >= 2)
    (a, b), (again, c) = terms
    require(a == again and a != b and a != c and b < c)
    _, _, columns = _projection_parts(obs, ref, weights, rows, (a, b, c), debit)
    require(blocked(*columns) == debit, "inconsistent center rank sum")
    load = Counter()
    charge = debit if debit == 2 else 2 * debit
    for key, scale in zip(
        (a, b, c), (1, 1, 1) if debit == 2 else (3, 2, 2), strict=True
    ):
        cost, floor = weights[key]
        load.update({j: v * scale for j, v in cost.items()})
        charge += floor * scale
    return dict(load), charge
