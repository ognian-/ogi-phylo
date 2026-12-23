#!/usr/bin/env python3
"""Verify chart overlap, conditional counts and two independent closed-form controls."""
import argparse
from collections import Counter
import json
from itertools import product
from pathlib import Path

from a15_d2_report import table
from a18_d2 import histogram, trees
from a20_d2_once import forbids, setup
from a23_joint_mixed import job
from a24_d2 import check, inputs, margin, text
from a24_d2_small import masks


def packed(path):
    raw = json.loads(path.read_text())
    out = Counter({tuple(r[:-1]): r[-1] for r in raw})
    check(len(raw) == len(out) and min(out.values()) > 0 and
          all(type(k) is int for r in raw for k in r), "malformed histogram")
    return out


def hierarchy(cuts, n):
    # Each imposed clade contributes an independent resolution of its
    # maximal children. A partial overlap with an earlier clade is fatal.
    slots = [1 << j for j in range(n)]
    count = 1
    for cut in sorted(cuts, key=int.bit_count):
        inside = [s for s in slots if s & cut]
        if sum(inside) != cut:
            return 0
        count *= trees(len(inside))
        slots = [s for s in slots if not s & cut] + [cut]
    return count*trees(len(slots))


def grants_given(cuts, n, events):
    """Direct power-set inversion on the little junctions left by fixed cuts."""
    family = sorted(cuts | {(1 << n)-1}, key=int.bit_count)
    buckets = {node: [] for node in family}
    fixed = base = 0
    for cut, repeated, single in events:
        if cut in cuts:
            fixed |= repeated
            base += single
        elif all(cut & t in (0, cut, t) for t in cuts):
            owner = next(t for t in family if cut & t == cut)
            buckets[owner].append((cut, repeated, single))
    joint = {(fixed, base): 1}
    slots = [1 << j for j in range(n)]
    for node in family:
        children = [s for s in slots if s & node]
        check(sum(children) == node, "inconsistent required cuts")
        slots = [s for s in slots if not s & node] + [node]
        offers = [(sum(1 << j for j, s in enumerate(children) if s & cut), r, v)
                  for cut, r, v in buckets[node]]
        k = len(offers)
        check(k <= 24, "unexpectedly large score-one component")
        # Initially entry M demands every grant edge in M. Subtract
        # strict supersets to count exactly the displayed grant edges.
        # Only pairwise compatible subsets can be displayed. These
        # form a down-set, so inversion on that support is sufficient.
        vals = {0: trees(len(children))}
        for i, (x, _, _) in enumerate(offers):
            conflict = sum(1 << j for j, (y, _, _) in enumerate(offers)
                           if x & y not in (0, x, y))
            for m in list(vals):
                if not m & conflict:
                    imposed = {y for j, (y, _, _) in enumerate(offers) if m >> j & 1}
                    vals[m | (1 << i)] = hierarchy(imposed | {x}, len(children))
        for j in range(k):
            for m in vals:
                if m >> j & 1:
                    vals[m ^ (1 << j)] -= vals[m]
        check(min(vals.values()) >= 0 and sum(vals.values()) == trees(len(children)),
              "bad grant inversion")
        # A site can be offered at more than one edge. Keep its identity
        # until this junction and all other junctions offering it are joined.
        outside = fixed
        future = 0
        for t in family:
            if t != node:
                for _, r, _ in buckets[t]:
                    outside |= r
                    if family.index(t) > family.index(node):
                        future |= r
        local = Counter()
        for m, number in vals.items():
            if not number:
                continue
            ids = scalar = 0
            for j, (_, r, v) in enumerate(offers):
                if m >> j & 1:
                    ids |= r
                    scalar += v
            local[ids & outside, scalar+(ids & ~outside).bit_count()] += number
        previous, joint = joint, Counter()
        for (u, a), p in previous.items():
            for (v, b), q in local.items():
                ids = u | v
                joint[ids & future, a+b+(ids & ~future).bit_count()] += p*q
    out = Counter()
    for (u, a), p in joint.items():
        out[u.bit_count()+a] += p
    return out


def one_each(n, labels, events=None):
    def subsets(cuts):
        items = sorted(cuts)
        for mask in range(1, 1 << len(items)):
            yield {x for j, x in enumerate(items) if mask >> j & 1}
    choices = [subsets(forbids(n, *mark)) for mark in masks(labels)]
    total = Counter()
    for parts in product(*choices):
        sign = (-1)**(sum(map(len, parts))-3)
        cuts = set().union(*parts)
        volume = hierarchy(cuts, n)
        if events is None:
            total[0] += sign*volume
            continue
        if volume:
            direct = grants_given(cuts, n, events)
            check(sum(direct.values()) == volume, "lost score-one resolutions")
            for credit, value in direct.items():
                total[credit] += sign*value
    return total if events is not None else total[0]


def credits(row, labels, owner):
    """Direct score-one counts from the original slots and full site identities."""
    parts = setup(row)
    n = parts[owner][0]
    check(len(labels) == n+1, "wrong score-one owner")
    total = {0: row["factor"]}
    for part, (width, _, grants) in parts.items():
        events = [(cut, ids, 0) for cut, ids in grants.items()]
        local = (one_each(width, labels, events) if part == owner else
                 grants_given(set(), width, events))
        prior, total = total, Counter()
        for c, v in prior.items():
            for t, w in local.items():
                total[c+t] += v*w
    return Counter({c: v for c, v in total.items() if v})


def audit(data, run, tables, maximum):
    old = data/"larch3-A23-B23.7YViPMG3/joint"
    row, labels, events, weights = inputs(data)
    n = len(labels)-1
    cap = len(row["probes"])
    first, second, third = masks(labels)
    scale = row["factor"]
    scalar = json.loads((old/"107-scalar.json").read_text())
    volume = Counter()
    for c, i, v in scalar[0]:
        volume[c] += v
    check(sum(volume.values()) == scale*trees(n), "wrong total")
    # Prove the A23 r12 marginal uses the same marked scores, accounting
    # for the pivot permutation and possible reversals of binary colors.
    _, marks = job(data, 107, "r12")
    owner = row["parts"][0][0]
    pivot = setup(row)[owner][1]
    from a20_d2_once import orient
    for a, mark in zip((first, second), marks[:2]):
        check(set(a) == {orient(x, n, pivot) for x in mark["mark"][1:]}, "changed pair")
    pair = packed(old/"107-12-2-r12.json")
    original_labels = list(labels)
    original_labels[pivot], original_labels[n] = original_labels[n], original_labels[pivot]
    one = credits(row, original_labels, owner)
    check(one and min(one.values()) > 0, "missing score-one assignments")
    workload = []
    ledger = []
    original = {}
    for h in range(-1, maximum+1):
        name = f"107-124-{h}" if h >= 0 else "107-4-0"
        mib = 8832 if h == 2 else 3840
        raw = text(labels if h >= 0 else margin(labels), events, weights, max(h, 0), cap, mib=mib)
        check((run/f"{name}.in").read_text() == raw, "different chain input")
        counts = packed(run/f"{name}.json")
        w = json.loads((run/f"{name}-work.json").read_text())
        check(0 < w["peak"] <= mib << 20 and 0 < w["work"] <= 500_000_000_000,
              "budget exceeded")
        workload.append([name, len(counts), *[w[k] for k in (
            "terms", "top", "joins", "discarded", "roots", "plans",
            "powers", "combinations", "work", "peak")]])
        if h < 0:
            check(all(i == j == 0 and 1 <= k <= 2 and 0 <= c <= cap for c, i, j, k in counts),
                  "wrong margin support")
            a, b = [v.bit_count() for v in third]
            m, rem = divmod(sum(volume.values()), trees(a+b-1))
            check(not rem and all(sum(v for key, v in counts.items() if key[-1] == t)
                                  == m*histogram(a, b, t) for t in (1, 2)), "scalar disagreement")
            marginal = Counter()
            for (c, i, j, k), v in counts.items():
                marginal[c] += v
            reduced = Counter()
            for c, i, v in scalar[3]:
                if i <= 2:
                    reduced[c] += v
            check(not (reduced-marginal) and not (marginal-volume), "invalid release")
            continue
        def price(i, j):
            return max(0, i-2)+max(0, j-2)
        check(all(min(i, j, k) >= 1 and k <= 2 and 0 <= c <= cap and price(i, j) <= h
                  for c, i, j, k in counts), "bad chain support")
        if h:
            check({q: v for q, v in counts.items() if price(*q[1:3]) < h} == original,
                  "changed price overlap")
        original = dict(counts)
        check({q[0]: v for q, v in counts.items() if q[1:] == (1, 1, 1)} == one,
              "wrong all-score-one count")
        paid = Counter()
        common = Counter()
        for (c, i, j, k), v in counts.items():
            paid[c, min(2, i), min(2, j), price(i, j)] += v
            common[c] += v
        check(not (paid-pair) and not (common-marginal), "exceeded the marginal")
        if h == 2:
            # At exact price two a clipped pair (1, 2) uniquely means
            # scores (1, 4), and (2, 1) uniquely means (4, 1).
            forward, reverse = (14, 1, 2, 2), (14, 2, 1, 2)
            numerator = paid[forward] * pair[reverse]
            denominator = paid[reverse] * pair[forward]
            check(12255 * denominator <= 100 * numerator < 12265 * denominator,
                  "changed directional fourth-mark survival")
        eligible = Counter()
        for (c, i, j, p), v in pair.items():
            if p <= h:
                eligible[c] += v
        for c in sorted(volume):
            a, b, v = eligible[c], marginal[c], common[c]
            check(max(0, a+b-volume[c]) <= v <= min(a, b), "invalid joint intersection")
            ledger.append([h, c, volume[c], a, b, v, a-v, b-v, volume[c]-a-b+v])
        c = row["target"]+h
        print(name, len(counts), "cells, credit", c, "pair", eligible[c], "joint", common[c])
    print("verified score-one intersection", sum(one.values()))
    tables.mkdir(parents=True, exist_ok=True)
    table(tables/"d2-chart-coupling.tsv", "budget credit volume pair fourth both pair_only fourth_only neither", ledger)
    table(tables/"d2-chart-work.tsv", "case cells terms top joins pruned roots plans powers combinations work peak_bytes", workload)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("data", type=Path)
    p.add_argument("run", type=Path)
    p.add_argument("tables", type=Path)
    p.add_argument("maximum", type=int, choices=(0, 1, 2))
    args = p.parse_args()
    audit(args.data, args.run, args.tables, args.maximum)
