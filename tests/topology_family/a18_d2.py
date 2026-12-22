#!/usr/bin/env python3
"""Check all emitted d2 event proofs independently, including unmodified boxes."""
import argparse
from collections import Counter
from functools import cache
from fractions import Fraction
import json
from math import factorial, prod
from pathlib import Path

from a17_d2_spectrum import tail, trees, two
from grammar import PUBLICATION
from optimal import check
from projections import records


@cache
def histogram(a, b, k):
    """Integer closed form, independent of the C++ ratios."""
    if k <= 0 or min(a, b) < k:
        return 0
    if k == 1:
        return trees(a)*trees(b)
    n = a + b
    u = prod(range(2*n-5, 2*n-2*k-1, -2)) * (2*n-3*k)
    u *= factorial(2*a-k-1) * factorial(2*b-k-1)
    v = factorial(k-1)*factorial(a-k)*factorial(b-k) << (n-2*k)
    check(u % v == 0, "nonintegral character spectrum")
    return u//v


def candidate_groups(parts, raw, probes):
    candidates = {}
    for site, masks, options in probes:
        proposals = []
        for color in range(1, 8):
            left = sum(1 << j for j, t in enumerate(masks) if not t & color)
            right = sum(1 << j for j, t in enumerate(masks) if t & color == t)
            if not left or not right:
                continue
            for node, ch in parts.items():
                branches = ch + [((1 << len(masks))-1) ^ node]
                l = [i for i, t in enumerate(branches) if t & left]
                r = [i for i, t in enumerate(branches) if t & right]
                fixed = [i for i in l if i not in r]
                free = [i for i in l if i in r]
                anchors = len(l) + len(r) - len(free)
                for a in range(max(2, len(fixed)), min(len(l), anchors-2)+1):
                    b = anchors-a
                    denom = trees(anchors-1)
                    check(raw % denom == 0, "uneven extensions")
                    x = sum(1 << i for i in fixed + free[:a-len(fixed)])
                    y = sum(1 << i for i in r if not x >> i & 1)
                    check((x.bit_count(), y.bit_count()) == (a, b), "missing anchors")
                    key = node, min(x, y), max(x, y)
                    proposals.append((raw//denom * two(a, b), site, color, node, a, b, key))
        if proposals:
            v = min(proposals)
            candidates.setdefault(v[-1], []).append(v)
    return list(candidates.values())


@cache
def residual(excess, vertices, cap):
    # Independent DP over feasible degree allocations. No convexity assumption.
    if excess == 0:
        return 1
    if not vertices or excess > vertices*cap:
        return 0
    return max(trees(2+d)*residual(excess-d, vertices-1, cap)
               for d in range(min(excess, cap)+1))


@cache
def at_most_three(a, b):
    return sum(histogram(a, b, j) for j in (1, 2, 3))


@cache
def largest(n, k, a, b):
    excess = n-k-3
    best = 0
    for d in range((excess+k)//(k+1), excess+1):
        outside = residual(excess-d, k, d)
        drop = n - (3+d)
        if min(a, b) <= 3+drop:
            local = trees(2+d)
        else:
            # Enumerate every distribution of losses, including the
            # extremum used in C++. Uniform extension is exact.
            exceptional = max(at_most_three(a-j, b-drop+j) for j in range(drop+1))
            local = trees(2+d)//trees(a+b-drop-1)*exceptional
        best = max(best, local*outside)
    return best


def constrained(parts, events, factor, target, owner, a, b):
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
            local[t] += c * (trees(degree-k) if x != owner else largest(degree+1, k, a, b))
        old, total = total, Counter()
        for t, c in local.items():
            for v, m in old.items():
                total[t+v] += c*m
    return sum(v for t, v in total.items() if t >= target)


def sweep(data, arm, candidates, raw):
    parts = dict(data["parts"])
    events = {x: Counter(dict(rows)) for x, rows in data["events"]}
    options = {s: cuts for s, m, cuts in data["probes"]}
    target, best, chosen = data["target"], data["upper"], {}
    low = 0
    thresholds, charges, stages = {}, {}, {}
    proposals = []
    for i, group in enumerate(candidates):
        cost, _, _, _, a, b, *_ = group[0]
        scale = raw // trees(a+b-1)
        if arm not in {"pilot", "conditional"}:
            cost = scale * sum(histogram(a, b, k) for k in (1, 2))
        proposals.append((Fraction(cost, len(group)), i, 2, cost))
    bound = [best, 0, 0, target, best, best]
    step = 0
    while proposals and (arm != "conditional" or step < 5):
        current = min(proposals)
        proposals.remove(current)
        _, i, limit, cost = current
        group = candidates[i]
        step += 1
        stages.setdefault(i, step)
        if arm == "conditional":
            _, _, _, node, a, b, *_ = group[0]
            cost = constrained(parts, events, data["factor"], target, node, a, b)
            charges[i] = cost
        low += cost
        if low >= best:
            break
        for _, site, *_ in group:
            if limit != 2:
                continue
            for cut in options[site]:
                owner = min((z for z in parts if z & cut == cut), key=int.bit_count)
                events[owner][cut] -= 1
                if not events[owner][cut]:
                    del events[owner][cut]
        thresholds[i] = limit if arm != "conditional" else 3
        target += len(group) * (2 if arm == "conditional" else 1)
        high = tail(parts, events, data["factor"], target)
        if low + high < best:
            best, chosen = low + high, thresholds.copy()
            bound = [data["upper"], sum(len(candidates[j]) for j in chosen), low, target, high, best]
        _, _, _, _, a, b, *_ = group[0]
        if arm == "adaptive" and limit + 1 < min(a, b):
            cost = raw // trees(a+b-1) * histogram(a, b, limit+1)
            proposals.append((Fraction(cost, len(group)), i, limit+1, cost))
    ledger = []
    for i, k in chosen.items():
        for j, (cost, site, color, node, a, b, (_, x, y)) in enumerate(candidates[i]):
            if arm not in {"pilot", "conditional"}:
                cost = raw // trees(a+b-1) * sum(histogram(a, b, v) for v in range(1, k+1))
            cost = charges.get(i, cost)
            ledger.append((site, color, node, a, b, x, y, k, 0 if j else cost, stages[i]))
    return bound, sorted(ledger)


def oracle(path):
    counts, anchors = [], []
    premises = json.loads((path/"anchors.json").read_text())
    for name, row in premises.items():
        box = int(name)
        raw = row["factor"] * prod(trees(len(ch)) for x, ch in row["parts"])
        candidates = candidate_groups(dict(row["parts"]), raw, row["probes"])
        for arm in ("pilot", "exact", "adaptive", "conditional"):
            bound, ledger = sweep(row, arm, candidates, raw)
            counts.append([box, arm, *bound])
            anchors.extend([box, arm, *values] for values in ledger)
    check(len(counts) == 388, "missing spectrum")
    (path/"oracle.json").write_text(json.dumps(dict(bounds=counts, sites=anchors),
                                                separators=(",", ":"), sort_keys=True)+"\n")
    for arm in ("pilot", "exact", "adaptive", "conditional"):
        subtotal = sum(r[-1] for r in counts if r[1] == arm)
        raised = sum(r[-3] > 2 for r in anchors if r[1] == arm)
        print(arm, "estimated total", subtotal, "raised", raised, flush=True)


def verify(path, data):
    prior = data/"larch3-A17-B17.qrfvZtIE/d2-fixed/all"
    out = path/"all"
    for src in sorted(prior.glob("*.tsv")):
        check(src.read_bytes() == (out/src.name).read_bytes(), "changed premise "+src.name)
    expected = json.loads((path/"oracle.json").read_text())
    for name, suffix in (("bounds", "cover"), ("sites", "sites")):
        actual = []
        for r in records(out/("spectrum-"+suffix+".tsv")):
            actual.append([v if k == "arm" else int(v, 16 if k in {"owner","split_a","split_b"} else 10)
                           for k, v in r.items()])
        check(sorted(expected[name]) == sorted(actual), "incorrect "+name+" ledger")
    earlier = list(records(PUBLICATION/"A17-B17/d2-spectrum.tsv"))
    for ref in earlier[:2]:
        row, = [v for v in expected["bounds"] if v[1] == "pilot" and v[0] == int(ref["box"])]
        check(row[2:] == list(map(int, list(ref.values())[1:])), "changed two-change comparison")
    check((path/"d2-cross.tsv").read_bytes() == (PUBLICATION/"A17-B17/d2-cross.tsv").read_bytes(),
          "independent intersection changed")
    old = list(records(path/"d2-cross.tsv"))[:-1]
    new = list(records(out/"spectrum-union.tsv"))
    check(len(old) == len(new) == 3, "missing exterior")
    for ref, row in zip(old, new):
        check(all(ref[k] == row[k] for k in ref) and row["box"] == "107" and
              row["required"] == "20" and row["score"] == "493", "incorrect union")
    print("verified every earlier TSV, 388 bounds,", len(expected["sites"]),
          "site records, three exterior intersections")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("data", type=Path, nargs="?")
    parser.add_argument("--emit", action="store_true")
    args = parser.parse_args()
    if args.emit:
        oracle(args.run)
    if args.data:
        verify(args.run, args.data)
