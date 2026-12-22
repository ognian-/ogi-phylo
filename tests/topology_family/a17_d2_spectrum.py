#!/usr/bin/env python3
"""Independently count A16/A17 overlap and test the two-change upper bound."""
import argparse
from collections import Counter
from functools import cache
from fractions import Fraction
from math import comb, prod
from pathlib import Path
import sys

from a15_d2_report import table
from a17_d2 import audit, cover, d, plans
from optimal import check
from projections import records


@cache
def trees(k):
    return prod(range(1, 2*k-2, 2))


@cache
def bipartitions(m):
    return sum(comb(m, i)*trees(i)*trees(m-i) for i in range(1, m))//2


def two(a, b):
    # The unrooted tree has a single change, or the two components at
    # the ends of the change path both have the same colour. A topology
    # can have multiple such explanations, so we take an upper bound.
    return trees(a)*trees(b) + bipartitions(a)*trees(b+1) + bipartitions(b)*trees(a+1)


def tail(parts, events, factor, target):
    total = Counter({0: factor})
    for x, ch in parts.items():
        degree = len(ch)
        weights = Counter({(0, 0): 1})
        for v in events[x].values():
            for (k, t), c in list(weights.items()):
                if k < min(target, degree - 2):
                    weights[k+1, t+v] += c
        local = Counter()
        for (k, t), c in weights.items():
            local[t] += c * trees(degree-k)
        old, total = total, Counter()
        for t, c in local.items():
            for v, m in old.items():
                total[t+v] += c*m
    return sum(v for t, v in total.items() if t >= target)


def split(parts, factor, probes, events, target):
    raw = factor * prod(trees(len(ch)) for ch in parts.values())
    candidates = {}
    for site, (masks, _) in probes.items():
        # Project to an induced binary character. Discard ambiguous
        # terminals. One fixed representative may be picked per incident
        # branch of this compulsory junction, including the parent side.
        proposals = []
        for color in range(1, 8):
            left = sum(1 << j for j, t in enumerate(masks) if not t & color)
            right = sum(1 << j for j, t in enumerate(masks) if t & color == t)
            if not left or not right:
                continue
            for node, ch in parts.items():
                branches = ch + [((1 << len(masks))-1) ^ node]
                aa = sum(bool(t & left) for t in branches)
                bb = sum(bool(t & right) for t in branches)
                anchors = sum(bool(t & (left | right)) for t in branches)
                for a in range(max(2, anchors-bb), min(aa, anchors-2)+1):
                    b = anchors-a
                    denom = trees(anchors-1)
                    check(raw % denom == 0, "uneven extension mass")
                    fixed = [i for i, t in enumerate(branches) if t & left and not t & right]
                    free = [i for i, t in enumerate(branches) if t & left and t & right]
                    l = sum(1 << i for i in fixed + free[:a-len(fixed)])
                    r = sum(1 << i for i, t in enumerate(branches) if t & right and not l >> i & 1)
                    check((l.bit_count(), r.bit_count()) == (a, b), "missing incident anchors")
                    probes_key = node, min(l, r), max(l, r)
                    proposals.append((raw//denom * two(a, b), site, color, node, a, b, probes_key))
        if proposals:
            v = min(proposals)
            candidates.setdefault(v[-1], []).append(v)
    low = 0
    best, choice = tail(parts, events, factor, target), []
    remaining = {node: counts.copy() for node, counts in events.items()}
    paid = []
    for group in sorted(candidates.values(), key=lambda xs: Fraction(xs[0][0], len(xs))):
        cost = group[0][0]
        low += cost
        if low >= best:
            break
        for i, (_, site, color, node, a, b, key) in enumerate(group):
            paid.append((cost if i == 0 else 0, site, color, node, a, b, key))
            for cut in probes[site][1]:
                owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                remaining[owner][cut] -= 1
                if not remaining[owner][cut]:
                    del remaining[owner][cut]
        high = tail(parts, remaining, factor, target+len(paid))
        if low + high < best:
            best, choice = low + high, paid.copy()
    return best, choice


def intersection(args, prior, units, winners):
    # Distinct mandatory hierarchies. Their conjunction specifies the
    # exact structural intersection, including every tied response.
    audit.prior = prior
    _, source, bans = audit.project_source(args.data, True)
    _, domains = plans(source, bans, records(prior/"witness-moments.tsv"))
    old = set(source)
    for m in sorted(source-{max(source)}):
        if max(map(len, d.parts(88, old-{m}).values())) <= 10:
            old.remove(m)
    both = old | domains["meet"]
    audit.charts, audit.moments = [], []
    audit.restricted("A16_A17", both, set(), units, winners)

    def minima(path, domain):
        return {int(r["exterior"]): int(r["count"]) for r in records(path)
                if r["domain"] == domain and int(r["score"]) == 493}

    earlier = minima(prior/"witness-exteriors.tsv", "relaxed")
    current = minima(args.run/"all/coarsen-exteriors.tsv", "meet")
    check(current == minima(args.run/"all/coarsen-exteriors.tsv", "address") ==
          minima(args.run/"all/coarsen-exteriors.tsv", "loss"), "A17 chart language changed")
    comparison = []
    for row in audit.charts:
        k, score, common = row[1], row[-2], row[-1]
        check(score == 493 and common <= min(earlier[k], current[k]), "wrong overlap count")
        comparison.append([k, earlier[k], current[k], common, earlier[k]+current[k]-common])
    check(len(comparison) == len(winners) == 3, "missing common exterior")
    comparison.append(["all", *(sum(x[i] for x in comparison) for i in range(1, 5))])
    table(args.out/"d2-cross.tsv", "exterior A16 A17 intersection union", comparison)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("data", type=Path)
    parser.add_argument("run", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    prior = args.data/"larch3-A16-B16.MlbTX4vQ/d2/all"
    ledger = {int(r["box"]): r for r in records(args.run/"all/coarsen-cover.tsv")}
    selected = {107, 3}
    summary, cuts = [], []
    current = {}
    old_price, old_solve, old_pairs = d.verify_prices, d.solve, d.verify_pairs

    class Complete(Exception):
        pass

    def solve(a, b, record, prices, pairs):
        current.update(record=record, forbidden=b)
        return old_solve(a, b, record, prices, pairs)

    def prices(rows, receipts, wide, tree, local):
        winners = old_price(rows, receipts, wide, tree, local)
        r = current["record"]
        box = int(r["box"])
        if r["branch"] == "root" and box in selected:
            detail = []
            row = cover(box, tree, current["forbidden"], wide, local, winners, int(r["upper"]),
                        probe=lambda *args: detail.append(split(*args)))
            check(row == list(map(int, ledger[box].values())), "native cover mismatch")
            best, choice = detail[0]
            for mass, site, color, node, a, b, (_, x, y) in choice:
                cuts.append((box, site, color, format(node, "x"), a, b, format(x,"x"), format(y,"x"), mass))
            low = sum(v[0] for v in choice)
            summary.append((box, row[-1], len(choice), low, row[8]+len(choice), best-low, best))
            selected.remove(box)
            if not selected:
                raise Complete
        return winners

    def pairs(receipts, units, answers, winners, prohibited):
        if next(iter(receipts.values()))["branch"] == "root":
            intersection(args, prior, units, winners)
        return old_pairs(receipts, units, answers, winners, prohibited)

    d.solve, d.verify_prices, d.verify_pairs = solve, prices, pairs
    sys.argv = ["audit", str(args.data), str(prior)]
    try:
        d.main()
    except Complete:
        pass
    check(not selected, "missing spectrum input")
    unaffected = sum(int(r["upper"]) for i, r in ledger.items() if i not in (107, 3, 99))
    summary.append(("with_A14_99", unaffected+sum(r[1] for r in summary), "-", "-", "-", "-",
                    unaffected+sum(r[-1] for r in summary)))
    table(args.out/"d2-spectrum.tsv", "box A17 paid low_limit raised_target high_limit combined", summary)
    table(args.out/"d2-spectrum-sites.tsv",
          "box site color owner anchors_left anchors_right split_a split_b first_low_limit", cuts)
    print("supplemental bound", summary[-1][-1])


if __name__ == "__main__":
    main()
