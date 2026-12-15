"""Prefix-only action topology prediction for the two-root triplet family.

Inputs are geo_panel.capture records. No continuation donor, outcomes,
branch files or native solver calls enter this module. The support includes
every eight-bit assignment feasible under any one current top genome.
"""

import frontier_trials as ft
import geo_panel as ep
import geo_work as g
import numpy as np
from geometry_forecast import support


def named_topology(x, code):
    """Match the canonical clades in flow_lineage.topology for one assignment."""
    r, bits = divmod(int(code), 256)
    clades = []
    for i, (a, b, c) in enumerate(x["groups"]):
        clades.append(sorted((a, b, c)))
        clades.append(sorted((a, c if bits & (1 << i) else b)))
    clades.extend(sorted(pair) for pair in x["anchors"][r])
    return ep.sha(g.encode(sorted(clades)))


def _chart_tie(x, context, optimal):
    """First new product among optimal responses at the changed parent.

    In one admission only that donor's physical parent gains productions.
    Native extension iterates the first new slot in name order. Within
    this pivot each slot takes old choices first then new. A fixed child
    topology can occur under more than one child genome. Preserve those
    distinctions when identifying the first possible pivot.
    """
    new = context[-1]
    old = [v for v in context[:-1] if v.key == new.key]
    slots = sorted(range(8), key=lambda j: min(x["groups"][j]))
    ref = bytes(1 << "ACGT".index(base) for base in x["reference"])

    def child(v, j):
        k = (v.bits >> j) & 1
        a, b, c = x["groups"][j]
        leaf, partner = (b, c) if k else (c, b)
        partition = tuple(sorted(((leaf,), tuple(sorted((a, partner))))))
        label = tuple((i, m) for i, m in enumerate(v.children[j]) if m != ref[i])
        return (label, partition), k

    orders = []
    for j in slots:
        previous = sorted({child(v, j) for v in old})
        edge = child(new, j)
        orders.append(([k for _, k in previous], None if edge in previous else edge[1]))

    def position(code):
        g.require(code // 256 == new.r, "unexpected parent of strict gain")
        digits = []
        pivot = None
        for t, (prior, added) in enumerate(orders):
            bit = (code >> slots[t]) & 1
            if pivot is None and added == bit:
                pivot = t
                digits.append(len(prior))
            elif bit in prior:
                digits.append(prior.index(bit))
            else:
                g.require(added == bit, "inconsistent chart order")
                digits.append(len(prior))
        g.require(pivot is not None, "old product tied for a strict gain")
        return pivot, tuple(digits)

    return min(optimal, key=position)


def forecast(record):
    """One selected code and full minimizer set per offer, including hold.

    Keep the earlier witness when possible. A strict price drop first
    considers the actual newly offered literal, then chart minimizers.
    """
    row, x, prefix, offers = ep.decode(record)
    scores = np.ravel(ft.scores(x))

    def advance(context, donors, prior=None):
        for tree in donors:
            context.append(tree)
            ids = support(context)
            cost = int(scores[ids].min())
            optimal = tuple(map(int, ids[scores[ids] == cost]))
            if prior is not None and prior["cost"] == cost:
                code = prior["code"]
                rule = "carry"
            elif tree.cost == cost:
                code = int(tree.r * 256 + tree.bits)
                rule = "literal"
            else:
                code = (
                    optimal[0] if len(optimal) == 1 else _chart_tie(x, context, optimal)
                )
                rule = "chart"
            g.require(code in optimal, "unreachable optimum")
            prior = {"code": code, "cost": cost, "optimal": optimal, "rule": rule}
        return prior

    now = advance([], prefix)
    answer = {}
    for candidate in row["candidates"]:
        name = candidate["id"]
        r = advance(list(prefix), offers[name], now)
        g.require(r["cost"] == candidate["physical"]["after"], "prefix price")
        answer[name] = dict(r, topology=named_topology(x, r["code"]))
    return answer
