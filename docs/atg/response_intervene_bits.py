"""Biallelic refinement forecasts using packed threshold sets over sites.

Column i lives at bit i. Child messages store the two disjoint sets of sites
forcing the reference allele or the other allele. Unmarked sites allow both.
Masks for committees of children live in a separate ten-bit coordinate space.
"""

from functools import cache
from itertools import zip_longest

import numpy as np

from directed_geometry import check
from frontier_trials import tree


def thresholds(sets):
    """Output[k-1] contains exactly the bits present in >=k inputs."""
    result = []
    for carry in sets:
        if not carry:
            continue
        for i, v in enumerate(result):
            result[i] = v | carry
            carry &= v
            if not carry:
                break
        if carry:
            result.append(carry)
    return result


def priority(exact, relaxed):
    delta = []
    for left, right in zip_longest(thresholds(exact), thresholds(relaxed), fillvalue=0):
        check(not right & ~left, "relaxed cost too large")
        delta.append(left & ~right)
    seen = 0
    for level in reversed(thresholds(delta)):
        sites = level & ~seen
        seen |= sites
        while sites:
            bit = sites & -sites
            yield bit
            sites ^= bit


def refine(base, parts):
    """Return a cost and a laminar set of new groups, without tree synthesis."""
    root = (1 << len(base)) - 1
    nodes = sorted(parts | {root} | set(base))
    kids = {n: [] for n in nodes}
    for i, n in enumerate(nodes[:-1]):
        parent = next(k for k in nodes[i + 1 :] if k & n == n)
        kids[parent].append(n)
    exact = base.copy()
    lower = base.copy()
    bills = []
    floors = []
    carriers = [n for n in nodes if kids[n]]
    for n in carriers:
        children = kids[n]
        r = thresholds(exact[k][0] for k in children)
        m = thresholds(exact[k][1] for k in children)
        want_r = want_m = 0
        for a, b in zip_longest(r, m, fillvalue=0):
            want_r |= a & ~b
            want_m |= b & ~a
            bills.append(a & b)
        exact[n] = want_r, want_m
        r = m = 0
        for k in children:
            r |= lower[k][0]
            m |= lower[k][1]
        lower[n] = r & ~m, m & ~r
        floors.append(r & m)
    bills.append(exact[root][1])
    floors.append(lower[root][1])
    # Compute the traceback on every site at once. At the multifurcation
    # a free child inherits the preferred allele of the star.
    inherited = {root: 0}
    stars = []
    for n in reversed(carriers):
        children = kids[n]
        if len(children) == 2:
            a, b = (lower[k] for k in children)
            state = (inherited[n] & ~(a[0] & b[0])) | (a[1] & b[1])
            for k in children:
                inherited[k] = state
        else:
            r, m = lower[n]
            default = m | (inherited[n] & ~r)
            for k in children:
                u, v = lower[k]
                inherited[k] = v | (default & ~u)
            stars.append(n)
    # Descending potential and original-site order are both essential.
    chosen = set()
    for bit in priority(bills, floors):
        pending = set()
        for n in stars:
            children = kids[n]
            group = sum(k for k in children if inherited[k] & bit)
            for sub in (group, n ^ group):
                if sub and sub != n and sub not in children:
                    pending.add(sub)
        if all((g & h) in (0, g, h) for g in pending for h in chosen):
            chosen.update(pending)
    return sum(v.bit_count() for v in bills), chosen


def packed(x):
    labels = list(x["leaves"])
    data = np.stack(
        [
            np.frombuffer(s.encode(), np.uint8)
            for s in [x["reference"], *[x["leaves"][k] for k in labels]]
        ]
    )
    alt = np.where(data == data[0], 0, data)
    check(np.all((alt == 0) | (alt == alt.max(0))), "expected biallelic columns")
    full = (1 << len(x["reference"])) - 1
    leaves = {}
    for k, row in zip(labels, alt[1:], strict=True):
        m = int.from_bytes(np.packbits(row != 0, bitorder="little"), "little")
        leaves[k] = full ^ m, m, 0

    @cache
    def branch(t):
        if isinstance(t, str):
            return leaves[t]
        (r, a, s), (u, b, d) = map(branch, t)
        force_r = r | u
        force_m = a | b
        return (
            force_r & ~force_m,
            force_m & ~force_r,
            s + d + (force_r & force_m).bit_count(),
        )

    return branch


def predict(x, codes, steps=4):
    branch = packed(x)
    keys, inverse = np.unique(codes, return_inverse=True)
    table = []
    for key in keys:
        top = tree(x, *divmod(int(key), 256))
        messages = list(map(branch, top))
        offset = sum(row[2] for row in messages)
        base = {1 << j: m[:2] for j, m in enumerate(messages)}
        groups = set()
        path = []
        for _ in range(steps + 1):
            s, new = refine(base, groups)
            path.append(s + offset)
            if not new:
                break
            groups.update(new)
        table.append(path + [path[-1]] * (steps + 1 - len(path)))
    return np.array(table)[inverse.ravel()].reshape(*codes.shape, steps + 1)
