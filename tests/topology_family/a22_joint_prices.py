"""Exact LP bounds on the mass of affordable score tuples, with primal and dual receipts."""
from itertools import product
from math import gcd
from optimal import check


def ratio_less(a, b, x, y):
    return a*y < x*b


def simplex(cap, columns):
    """Max sum x subject to Ax <= cap, x >= 0. Each column lists its unit entries.

    The basis starts with identity slack columns. Store adj(B) and adj(B)*cap,
    with D = det(B) positive. All exchanges are fraction-free. Return an optimal
    primal and dual in units of 1/D. The caller verifies feasibility separately.
    """
    m = len(cap)
    n = len(columns)
    vectors = list(columns) + [(i,) for i in range(m)]
    basis = list(range(n, n+m))
    adj = [[int(i == j) for j in range(m)] for i in range(m)]
    masses = list(cap)
    det = 1
    visited = set()
    bland = False
    pivots = 0
    while True:
        signature = tuple(sorted(basis))
        if signature in visited:
            bland = True
        visited.add(signature)
        active = [a for k, a in zip(basis, adj) if k < n]
        dual = [sum(v) for v in zip(*active)] if active else [0]*m
        # Maximal violation first, switching permanently to Bland on repetition.
        best = 0
        entering = None
        for k, col in enumerate(vectors):
            gain = (det if k < n else 0)-sum(dual[j] for j in col)
            if gain > best:
                best = gain
                entering = k
                if bland:
                    break
        if entering is None:
            primal = {k: v for k, v in zip(basis, masses) if k < n and v}
            common = gcd(det, *dual, *primal.values())
            return (det//common, [x//common for x in dual],
                    {k: x//common for k, x in primal.items()}, pivots)
        direction = [sum(r[j] for j in vectors[entering]) for r in adj]
        leaving = None
        for i, d in enumerate(direction):
            if d <= 0:
                continue
            if (leaving is None or ratio_less(masses[i], d, masses[leaving], direction[leaving])
                    or (masses[i]*direction[leaving] == masses[leaving]*d and basis[i] < basis[leaving])):
                leaving = i
        check(leaving is not None, "unbounded packing")
        q = direction[leaving]
        row = adj[leaving]
        amount = masses[leaving]
        for i, d in enumerate(direction):
            if i == leaving or (not d and q == det):
                continue
            masses[i], rem = divmod(q*masses[i]-d*amount, det)
            check(not rem and masses[i] >= 0, "invalid basis mass")
            target = adj[i]
            for j, v in enumerate(row):
                target[j], rem = divmod(q*target[j]-d*v, det)
                check(not rem, "inexact basis exchange")
        det = q
        basis[leaving] = entering
        pivots += 1


def model(rows, known):
    """Use one marginal partition per mark or a known-cell and residual partition per pair.

    Marks are indexed from zero. Each row's last bin pools larger scores.
    Known cells (including structural zeroes) always represent exact score pairs.
    """
    check(rows and all(len(r) >= 3 and sum(r) == sum(rows[0]) and min(r) >= 0 for r in rows),
          "inconsistent capacities")
    ceilings = list(map(len, rows))
    capacity = {}
    uncovered = set(range(len(rows)))
    for (a, b), cells in sorted(known.items()):
        check(0 <= a < b < len(rows), "unknown pair")
        uncovered.difference_update((a, b))
        first, second = list(rows[a]), list(rows[b])
        for (u, v), amount in sorted(cells.items()):
            check(min(u, v) > 0 and amount >= 0, "invalid joint cell")
            ceilings[a] = max(ceilings[a], u+1)
            ceilings[b] = max(ceilings[b], v+1)
            first[min(u, len(first))-1] -= amount
            second[min(v, len(second))-1] -= amount
            capacity[a, b, u, v] = amount
        for i, value in enumerate(first, 1):
            capacity[a, b, i, 0] = value
        for i, value in enumerate(second, 1):
            capacity[a, b, 0, i] = value
    for a in sorted(uncovered):
        for i, value in enumerate(rows[a], 1):
            capacity[a, a, i, 0] = value
    check(min(capacity.values()) >= 0, "overspent marginal")

    def labels(scores):
        for (a, b), cells in sorted(known.items()):
            u, v = scores[a], scores[b]
            if (u, v) in cells:
                yield a, b, u, v
            else:
                yield a, b, min(len(rows[a]), u), 0
                yield a, b, 0, min(len(rows[b]), v)
        for a in sorted(uncovered):
            yield a, a, min(len(rows[a]), scores[a]), 0

    return capacity, ceilings, labels


def choices(ceilings, sizes, slack):
    check(len(sizes) == len(ceilings) and min(sizes) >= 1 and slack >= 0, "bad budget")
    for scores in product(*(range(1, n+1) for n in ceilings)):
        if sum(m*max(0, i-2) for m, i in zip(sizes, scores)) <= slack:
            yield scores


def verify(capacity, ceilings, labels, sizes, slack, det, dual, primal):
    """Verify every dual inequality and one feasible matching fractional packing."""
    check(det > 0 and all(k in capacity and v > 0 for k, v in dual.items()), "bad dual")
    check(all(v > 0 for v in primal.values()), "bad primal")
    left = dict(capacity)
    for k in left:
        left[k] *= det
    seen = 0
    for scores in choices(ceilings, sizes, slack):
        cell = tuple(labels(scores))
        check(sum(dual.get(k, 0) for k in cell) >= det, "uncovered tuple")
        if scores in primal:
            seen += 1
            for k in cell:
                left[k] -= primal[scores]
    check(seen == len(primal) and min(left.values()) >= 0, "overspent primal")
    value = sum(capacity[k]*v for k, v in dual.items())
    check(value == sum(primal.values()), "nonzero primal-dual gap")
    return value//det


def grouped(known):
    """Scores one and two have equal penalties. Check pair support symmetry."""
    if len(set(i for pair in known for i in pair)) != 2*len(known):
        return False
    for cells in known.values():
        for u, v in cells:
            if u <= 2 and (3-u, v) not in cells:
                return False
            if v <= 2 and (u, 3-v) not in cells:
                return False
    return True


def price(rows, known, sizes, slack, compress=True):
    capacity, ceilings, labels = model(rows, known)
    compress = compress and grouped(known)

    def group(k):
        a, b, i, j = k
        return (a, b, 1 if i == 2 else i, 1 if j == 2 else j) if compress else k

    # Coarsen identical loss classes only for the solver. Lift every positive
    # primal column back to the original score bins before certification.
    caps = {}
    members = {}
    for k, v in capacity.items():
        key = group(k)
        caps[key] = caps.get(key, 0)+v
        members.setdefault(key, []).append(k)
    active = {k: j for j, k in enumerate(k for k, v in caps.items() if v)}
    cols = {}
    for scores in choices(ceilings, sizes, slack):
        if compress and 2 in scores:
            continue
        cell = tuple(labels(scores))
        if all(k in active for k in cell):
            col = tuple(active[k] for k in cell)
            cols.setdefault(col, scores)
    det, y, x, steps = simplex([caps[k] for k in active], cols)
    vertices = list(cols.values())
    dual = {}
    for k in capacity:
        key = group(k)
        p = y[active[key]] if caps[key] else det
        if p:
            dual[k] = p
    primal = {}
    left = {k: v*det for k, v in capacity.items()}
    for j, value in x.items():
        scores = vertices[j]
        while value:
            selected = []
            assign = list(scores)
            for key in labels(scores):
                choices_left = members[key]
                while choices_left and not left[choices_left[-1]]:
                    choices_left.pop()
                check(choices_left, "exhausted merged capacity")
                k = choices_left[-1]
                selected.append(k)
                a, b, u, v = k
                if u == 2:
                    assign[a] = u
                if v == 2:
                    assign[b] = v
            check(list(labels(assign)) == selected, "unliftable score vector")
            delta = min(value, *(left[k] for k in selected))
            for k in selected:
                left[k] -= delta
            key = tuple(assign)
            primal[key] = primal.get(key, 0)+delta
            value -= delta
    bound = verify(capacity, ceilings, labels, sizes, slack, det, dual, primal)
    return bound, (det, dual, primal), (len(active), len(cols), steps)
