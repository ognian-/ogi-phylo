"""Exploratory packed quartet approximation to the first two paid releases."""

from functools import cache
from itertools import combinations

import numpy as np

import response_intervene_bits as packed
from directed_geometry import check


def binary(roots, calc):
    messages = list(map(calc, roots))
    base = {1 << j: m[:2] for j, m in enumerate(messages)}

    def ordered(t):
        if isinstance(t, str):
            return t, t
        (a, left), (_b, right) = sorted(ordered(k) for k in t)
        return a, (left, right)

    root = (1 << len(base)) - 1
    groups = set()
    by_id = {1 << i: ordered(t) for i, t in enumerate(roots)}
    edges = {root: sorted(by_id, key=by_id.get)}
    for _ in range(4):
        _, new = packed.refine(base, groups)
        if not new:
            break
        for parent, prior in list(edges.items()):
            forms = {}
            for g in new:
                members = tuple(j for j, k in enumerate(prior) if k & g == k)
                if len(members) >= 2 and sum(prior[j] for j in members) == g:
                    forms[g] = members
            if not forms:
                continue
            for n in [parent, *forms]:
                edges[n] = []
            for n in sorted(forms, key=lambda z: (len(forms[z]), forms[z])) + prior:
                up = min(
                    (k for k in forms if k != n and n & k == n),
                    key=int.bit_count,
                    default=parent,
                )
                edges[up].append(n)
        groups.update(new)
    if any(len(v) != 2 for v in edges.values()):
        return None

    def build(n):
        if n in by_id:
            return by_id[n][1]
        return tuple(build(k) for k in edges[n])

    return build(root)


def support(a, b, c, d):
    return (a[0] & b[0] & c[1] & d[1]) | (a[1] & b[1] & c[0] & d[0])


def join(a, b):
    clash = (a[0] & b[1]) | (a[1] & b[0])
    return ((a[0] | b[0]) & ~clash, (a[1] | b[1]) & ~clash)


def replace(tree, carrier, choice):
    if tree == carrier:
        return choice
    if isinstance(tree, str):
        return tree
    return tuple(replace(k, carrier, choice) for k in tree)


def high_refs(x):
    return sum(
        1 << j
        for j, ref in enumerate(x["reference"])
        if any(row[j] < ref for row in x["leaves"].values())
    )


def indices(flags):
    out = []
    while flags:
        out.append(flags & -flags)
        flags &= flags - 1
    return out


def nominations(first, second, old, higher, left, right):
    active = indices(first | second)
    pairs = list(combinations(active[:9], 2))[:8]
    if len(pairs) < 8:
        pairs.extend(
            sorted((min(a, b), max(a, b)) for a in active for b in indices(old))
        )
    used = 0
    for a, b in pairs[:8]:
        winner = a if a & higher else b
        if winner & (used | old):
            continue
        if winner & first:
            used |= first
            yield left, right, first
        else:
            used |= second
            yield right, left, second


def offers(tree, calc, full, high):
    out = []

    def visit(t, exterior):
        if isinstance(t, str):
            return
        sides = [(t[0], t[1]), (t[1], t[0])]
        for group, sibling in sides:
            if isinstance(group, str):
                continue
            left, right = group
            a, b, c, d = calc(left), calc(right), calc(sibling), exterior
            old = support(a, b, c, d)
            debit = old.bit_count()
            if debit < 1 or debit > 3:
                continue
            first = support(a, c, b, d)
            second = support(b, c, a, d)
            if max(first.bit_count(), second.bit_count()) <= debit:
                continue
            higher = (exterior[0] & high) | (exterior[1] & ~high)
            for x, y, mask in nominations(first, second, old, higher, left, right):
                gain = mask.bit_count() - debit
                if gain > 0:
                    out.append((gain, t, (y, (x, sibling))))
        for group, sibling in sides:
            visit(group, join(exterior, calc(sibling)))

    visit(tree, (full, 0))
    return out


def evaluate(x, codes):
    calc = packed.packed(x)
    full = (1 << len(x["reference"])) - 1
    high = high_refs(x)

    def score(t):
        return calc(t)[2] + calc(t)[1].bit_count()

    @cache
    def best(tree):
        items = offers(tree, calc, full, high)
        gain = max((r[0] for r in items), default=0)
        return [r for r in items if r[0] == gain]

    keys, inv = np.unique(codes, return_inverse=True)
    table = []
    for key in keys:
        roots = packed.tree(x, *divmod(int(key), 256))
        t = binary(roots, calc)
        if t is None:
            table.append([-1] * 7)
            continue
        start = score(t)
        moves = best(t)
        if not moves:
            table.append([start, start, start, start, start, start, 0])
            continue
        costs = []
        for gain, where, choice, *_ in moves:
            alt = replace(t, where, choice)
            sixth = score(alt)
            check(sixth == start - gain, "wrong price")
            following = best(alt)
            terminal = sixth - (following[0][0] if following else 0)
            costs.append(terminal)
        table.append(
            [
                start,
                start - moves[0][0],
                costs[0],
                min(costs),
                max(costs),
                np.mean(costs),
                len(costs),
            ]
        )
    return np.array(table)[inv.ravel()].reshape(*codes.shape, -1)
