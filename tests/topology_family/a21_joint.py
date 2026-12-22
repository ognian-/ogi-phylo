"""A21 supplemental d2 joint signed histograms on a fixed compulsory hierarchy."""
from collections import Counter
from functools import cache
from math import prod
from time import monotonic

from a18_d2 import histogram, trees
from a20_d2_once import setup, orient, solve
from a21_joint_profiles import check, colors, STATES, BITS, response, counts, terms, coupled, join


@cache
def scalar_response(code, high, unused):
    """Single-mark integer marginal by the rooted edge insertion identity."""
    a, b, u = (code >> shift & 255 for shift in (0, 8, 16))
    total = a+b
    if not min(a, b):
        return [(0 if a else 1 if b else 2, 0, 0, trees(total+u))]
    extent = trees(total+u)//trees(total)
    l = r = 0
    values = []
    for score in range(1, min(high, a, b)+1):
        mass = (2*total-3)*histogram(a, b, score)
        l += mass-histogram(a, b+1, score)
        r += mass-histogram(a+1, b, score)
        for mask, v in enumerate((l, r, mass-l-r)):
            check(v >= 0, "negative rooted marginal")
            if v:
                values.append((mask, score, 0, v*extent))
    return values


def joint(junction, marks, threshold, max_i=3, max_j=3, verbose=False, prune=False):
    """Count once per credited site, convolving two exact induced Fitch scores."""
    n, pivot, initial = junction
    check(n <= 255 and len(marks) in (1, 2), "invalid joint junction")
    all_bits = (1 << (n+1))-1
    if len(marks) == 2:
        labels = colors(n, marks)
        groups = STATES
        roots = response
    else:
        l, r = marks[0]
        labels = [0 if l >> k & 1 else 1 if r >> k & 1 else 2 for k in range(n+1)]
        groups = ((1, 3), (2, 3), (3, 3))
        roots = scalar_response
    labels[pivot], labels[n] = labels[n], labels[pivot]
    def cut(x):
        k = orient(x, n, pivot)
        return all_bits ^ k if k >> n else k
    events = {cut(x): v for x, v in initial.items()}
    row = sorted(events, key=lambda x: (x.bit_count(), x))
    adjacency = [sum(1 << j for j, y in enumerate(row) if x & y) for x in row]
    weights = []
    started = monotonic()
    work = Counter()

    # Saturating a score leaves no further union step on that mark.
    # All selected root profiles plus all uncontracted terminals must
    # already have a nonempty intersection, exterior included.
    full = sum(BITS[label] for label in labels)
    use = prune and len(marks) == 2
    if use:
        check(n < 255, "packed saturation overflow")
        left, right = [tuple(255*sum(BITS[m] for m, pair in enumerate(groups) if pair[t] == c)
                          for c in (1, 2)) for t in (0, 1)]

    def impossible(u, i, j):
        if i < max_i and j < max_j:
            return False
        rest = full-u
        return (i == max_i and rest & left[0] and rest & left[1] or
                j == max_j and rest & right[0] and rest & right[1])

    def settle(t, q, keep):
        return min(threshold, t+(q & ~keep).bit_count()), q & keep

    @cache
    def child(i, keep):
        out = Counter()
        for (u, l, r, t, q), v in weights[i].items():
            out[u, l, r, *settle(t, q, keep)] += v
        return {k: v for k, v in out.items() if v}

    def times(f, g):
        out = Counter()
        work["pairs"] += len(f)*len(g)
        for (u, i, j, t, q), v in f.items():
            for (du, di, dj, dt, dq), w in g.items():
                if i+di <= max_i and j+dj <= max_j:
                    if use and impossible(u+du, i+di, j+dj):
                        continue
                    check(not q & dq, "duplicate grant across components")
                    out[u+du, i+di, j+dj, min(t+dt, threshold), q | dq] += v*w
        work["peak_product"] = max(work["peak_product"], len(out))
        return {k: v for k, v in out.items() if v}

    @cache
    def subsets(mask, keep):
        if not mask:
            return {(0, 0, 0, 0, 0): 1}
        component = front = mask & -mask
        while front:
            v = front & -front
            x = mask & adjacency[v.bit_length()-1] & ~component
            component |= x
            front = (front ^ v) | x
        if component != mask:
            return times(subsets(component, keep), subsets(mask ^ component, keep))
        i = max((i for i in range(len(row)) if mask >> i & 1), key=lambda j: (mask & adjacency[j]).bit_count())
        out = Counter(subsets(mask ^ (1 << i), keep))
        out.update(times(child(i, keep), subsets(mask & ~adjacency[i], keep)))
        return {k: v for k, v in out.items() if v}

    for index, x in enumerate(row+[(1 << n)-1]):
        inner = sum(1 << j for j, y in enumerate(row) if y != x and y & x == y)
        above = 0
        for y in row:
            if x != y and x & y == x:
                above |= events[y]
        grant = events.get(x, 0)
        base = sum(BITS[labels[i]] for i in range(n) if x >> i & 1)
        vals = Counter()
        support = subsets(inner, above | grant)
        work["subsets"] += len(support)
        if verbose:
            print("enter", index, x.bit_count(), len(support), round(monotonic()-started, 3), flush=True)
        for (u, a, b, t, q), v in support.items():
            for m, i, j, w in roots(base-u, max_i-a, max_j-b):
                if use and impossible(base-BITS[m], i+a, j+b):
                    continue
                vals[m, i+a, j+b, t, q] += v*w
        check(all(z >= 0 for z in vals.values()), "negative joint chart value")
        work["responses"] += len(vals)
        if x == (1 << n)-1:
            total = Counter()
            for (m, i, j, t, q), v in vals.items():
                check(not q, "unresolved site grant")
                _, di, dj = join(groups[m], groups[labels[n]])
                if i+di <= max_i and j+dj <= max_j and v:
                    total[t, i+di, j+dj] += v
            work["cached"] = subsets.cache_info().currsize
            work["seconds"] = round(monotonic()-started, 3)
            if verbose:
                print(counts.cache_info(), terms.cache_info(), coupled.cache_info(), work, flush=True)
            subsets.cache_clear()
            child.cache_clear()
            return total, work
        correction = Counter()
        for (m, i, j, t, q), v in vals.items():
            if v:
                key = base-BITS[m], i, j
                correction[*key, *settle(t, q, above)] -= v
                correction[*key, *settle(t, q | grant, above)] += v
        weights.append({k: v for k, v in correction.items() if v})


def pair(row, stages, limit, hi=3, hj=3, verbose=False, prune=False):
    (owner, x, y), (other, z, t) = [v["mark"] for v in stages[:2]]
    check(owner == other, "different marked junctions")
    junctions = setup(row)
    data, work = joint(junctions[owner], ((x, y), (z, t)), limit, hi, hj, verbose, prune)
    merged = Counter({(0, 0, 0): row["factor"]})
    for key, junction in junctions.items():
        local = data if key == owner else {(s, 0, 0): v for (s, m), v in solve(junction, (0, 0), limit, ()).items()}
        old, merged = merged, Counter()
        for (q, i, j), v in old.items():
            for (r, a, b), w in local.items():
                merged[min(limit, q+r), i+a, j+b] += v*w
    return merged, work


def margins(row, stages, high, verbose=False):
    """Exact marginal cost and total distinct credits without earlier exclusions."""
    junctions = setup(row)
    threshold = len(row["probes"])
    original = Counter({0: row["factor"]})
    owners = {item["mark"][0] for item in stages}
    check(len(owners) == 1, "marks belong to separate junctions")
    target, = owners
    for part, junction in junctions.items():
        if part == target:
            continue
        local = solve(junction, (0, 0), threshold, ())
        old, original = original, Counter()
        for u, w in old.items():
            for (v, _), x in local.items():
                original[u+v] += w*x
    job = junctions[target]
    total = Counter()
    for (v, _), x in solve(job, (0, 0), threshold, ()).items():
        for u, w in original.items():
            total[u+v] += w*x
    expected = row["factor"]*prod(trees(len(ch)) for part, ch in row["parts"])
    check(sum(total.values()) == expected, "wrong hierarchy count")
    for item in stages:
        owner, x, y = item["mark"]
        raw, work = joint(job, ((x, y),), threshold, high, 0, verbose)
        distribution = Counter()
        for (c, i, _), v in raw.items():
            for t, w in original.items():
                distribution[c+t, i] += v*w
        for c, n in total.items():
            tail = n-sum(distribution[c, s] for s in range(1, high+1))
            check(tail >= 0 and not distribution[c, 0], "inconsistent single margin")
            distribution[c, high+1] = tail
        check(sum(distribution.values()) == expected, "marginal residual mismatch")
        yield distribution, work
