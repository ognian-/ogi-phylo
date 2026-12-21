#!/usr/bin/env python3
"""A13 exploratory weighted d6 cut responses. See publication/A13-weighted.md.

python3 -B tests/topology_family/a13_weighted.py R21_ARCHIVE A13_RUN/all CROSS_DIR OUT_DIR
The verified all-box ledger and the separate a13_cross.py replay are premises.
No Python is involved in the native computation or verification of A13.
"""

import argparse
from collections import Counter
from functools import cache, reduce
from itertools import product
from math import comb, prod
from operator import or_
from pathlib import Path

from a6_report import ratio
from a13_response import OPTIMAL
from boxes import constraints
from campaign import table
from independent import dataset, hierarchy
from joint import read
from optimal import check, trees
from projections import records
from resumed import terminals


@cache
def resolve(counts):
    """Distribution of root Fitch masks over all named binary resolutions.

    A deterministic multiset of child masks is sufficient for the recurrence.
    Multiplication by binomial coefficients restores the choice of child names.
    Always put one particular child of the first type on the left.
    """
    if len(counts) == 1:
        (state, n), = counts
        return ((state, prod(range(1, 2 * n - 2, 2))),)
    weights = Counter()
    ranges = [range(int(i == 0), n + 1) for i, (_, n) in enumerate(counts)]
    for take in product(*ranges):
        right = tuple((m, n - k) for (m, n), k in zip(counts, take) if n != k)
        if not right:
            continue
        left = tuple((m, k) for (m, _), k in zip(counts, take) if k)
        ways = prod(comb(n - (i == 0), k - (i == 0)) for i, ((_, n), k) in enumerate(zip(counts, take)))
        for x, a in resolve(left):
            for y, b in resolve(right):
                weights[(x & y) or (x | y)] += ways * a * b
    return tuple(sorted(weights.items()))


def multiply(a, b):
    """Product of polynomials in the counts of each child mask."""
    c = Counter()
    for x, f in a.items():
        for y, g in b.items():
            c[tuple(sorted(x + y))] += f * g
    return {s: w for s, w in c.items() if w}


def resolve_banned(kids, states, bans):
    """Inclusion-exclusion grouped by maximal selected bans.

    Each selected block is collapsed to a single child with its *own*
    distribution under all nested bans. The maximal selected blocks form
    a disjoint set. A pivot may be absent from this set but selected
    inside another block, so nested calls must see the original bans.
    """
    def child(distribution):
        return {(s,): ways for s, ways in distribution.items()}

    @cache
    def free(scope):
        terms = {(): 1}
        for v in kids:
            if v & scope:
                check(v & scope == v, "projection splits a required child")
                terms = multiply(terms, child(states[v]))
        return terms

    @cache
    def polynomial(scope, events):
        if not events:
            return free(scope)
        used = reduce(or_, events)
        if scope != used:
            return multiply(free(scope ^ used), polynomial(used, events))
        block = max(events, key=lambda x: sum(bool(x & y) for y in events))
        terms = Counter(polynomial(scope, events - {block}))
        disjoint = frozenset(x for x in events if not x & block)
        terms.subtract(multiply(child(domain(block)), polynomial(scope ^ block, disjoint)))
        return {s: w for s, w in terms.items() if w}

    @cache
    def domain(scope):
        events = frozenset(x for x in bans if x != scope and x & scope == x)
        counts = Counter()
        for children, w in polynomial(scope, events).items():
            for mask, value in resolve(tuple(sorted(Counter(children).items()))):
                counts[mask] += w * value
        check(all(value >= 0 for value in counts.values()), "negative root multiplicity")
        return {s: f for s, f in counts.items() if f}

    out = domain(sum(kids))
    free.cache_clear()
    polynomial.cache_clear()
    domain.cache_clear()
    return out


def distribution(n, cut, tips, projection, signature):
    """Exact counts at one pattern, charging each ban to its least enclosing clade."""
    need, bans = projection
    check(cut in need and cut not in bans and sum(tips) == cut, "wrong boundary")
    states = {t: {s: 1} for t, s in zip(tips, signature, strict=True)}
    for mask, kids in hierarchy(n, sorted(need | {(1 << n) - 1})).items():
        if mask & cut == mask:
            local = frozenset(b for b in bans if b & mask == b)
            bans -= local
            states[mask] = resolve_banned(kids, states, local)
    check(not bans, "ignored ban")
    return states[cut]


def literal_checks():
    """Compare every mask multiplicity to independent insertion trees on six named tips."""
    tips = [1 << i for i in range(6)]
    for signature in ((1, 1, 2, 2, 2, 1), (2, 8, 2, 4, 1, 4)):
        for extra, ban in (((), ()), ((), (3, 5, 7, 24, 31)), ((3, 28), (12, 24, 31, 35))):
            need = frozenset((63, *extra))
            banned = frozenset(ban)
            expected = Counter()
            for tree in trees(6):
                seen = set()

                def visit(t):
                    if isinstance(t, int):
                        return tips[t], signature[t]
                    a, x = visit(t[0])
                    b, y = visit(t[1])
                    seen.add(a | b)
                    return a | b, (x & y) or (x | y)

                _, mask = visit(tree)
                if need <= seen and not banned & seen:
                    expected[mask] += 1
            computed = distribution(6, 63, tips, (need, banned), signature)
            check(computed == expected and expected, "literal root counts disagree")


def restrictions(keys, charges, domains, i):
    """Necessary root masks if class i can tie against every class in the pool.

    Each rival has a budget of slack when every pattern is independently
    as favorable as possible. A fixed mask cannot consume more than this
    slack on its own. Different rivals can forbid different masks.
    """
    allowed = [set(d) for d in domains]
    for j in range(len(keys)):
        deltas = [{m: p[m][j] - p[m][i] for m in d} for d, p in zip(domains, charges, strict=True)]
        best = [max(row.values()) for row in deltas]
        slack = sum(best) + keys[j][0] - keys[i][0]
        if slack < 0:
            return None
        for keep, gain, maximum in zip(allowed, deltas, best, strict=True):
            keep.difference_update(m for m, g in gain.items() if maximum - g > slack)
    return [(g, keep) for g, keep in enumerate(allowed) if len(keep) < len(domains[g])]


def replay(archive, current, cross, out):
    # The independent cross-box replay supplies the compressed keys. The
    # grammar, its parent certificates and the native bounds are premises.
    from a13_cross import feasible, patterns

    witness = archive / "candidate/panels/validation/cold/d6/solution/witness.pb"
    names, columns, *_ = dataset(witness, current)
    n = len(names)
    report = read(current / "disjoint.json")
    plan = read(current / "RESULT.json")
    check(report["responses"] and not report["conditional"] and
          plan["certificate"]["lower"] == plan["upper"] == report["ceiling"], "uncertified optimum")
    boxes = {int(r["seed"]): r for r in terminals(current).values()}
    optimal = {int(r["box"]): r for r in records(current / "optimal.tsv", OPTIMAL)}
    cuts = {int(row["cut"], 16) for row in optimal.values()}
    check(len(cuts) == 1 and len(boxes) == 216 and boxes.keys() == optimal.keys(), "wrong d6 panel")
    cut = cuts.pop()
    tips = [1 << i for i in range(n) if cut >> i & 1]
    check(len(tips) == 95, "unexpected d6 boundary")
    total = sum(int(r["mass"]) for r in boxes.values())
    check(str(total) == report["residual"] and
          str(sum(int(r["upper"]) for r in optimal.values())) == report["optimal_upper"], "wrong ledger")
    projections = {}
    for box, row in boxes.items():
        required, forbidden = constraints(row, n)
        need = frozenset(m for m in required if m & cut == m)
        bans = frozenset(m for m in forbidden if m & cut == m and all(m & r in (0, m, r) for r in need))
        check(cut in need and cut not in bans, "foreign projection")
        projections[box] = need, bans

    sites = [int(x["site"]) for x in records(cross / "d6-cross-sites.tsv", ["site"])]
    check(sites == sorted(set(sites)) and 1 <= min(sites) <= max(sites) <= len(columns), "bad sites")
    fields = "box class score states ways cut_trees hierarchy paired combined".split()
    variants, labels, baseline = {}, {}, Counter()
    for r in records(cross / "d6-cross-keys.tsv", fields):
        box, i = int(r["box"]), int(r["class"]) - 1
        check((box, i) not in variants and box in boxes and
              len(r["states"]) == len(sites) and r["cut_trees"] == optimal[box]["cut_trees"], "bad row")
        key = int(r["score"]), int(r["states"], 16)
        check(labels.setdefault(i, key) == key, "inconsistent class")
        ways, trees = int(r["ways"]), int(r["cut_trees"])
        check(ways > 0 and trees > 0 and all(r[s] in ("0", "1") for s in fields[-3:]) and
              r["combined"] <= min(r["paired"], r["hierarchy"]), "bad cross-box flags")
        variants[box, i] = ways, trees, int(r["hierarchy"]), int(r["combined"])
        baseline[box, "pooled"] += ways * trees
        for flag in fields[-3:]:
            baseline[box, flag] += ways * trees * int(r[flag])
    header = "box native pooled hierarchy paired combined".split()
    rows = list(records(cross / "d6-cross-boxes.tsv", header))
    check([int(r["box"]) for r in rows] == sorted(boxes), "missing cross-box count")
    for row in rows:
        box = int(row["box"])
        check(row["native"] == optimal[box]["upper"] and
              all(int(row[k]) == baseline[box, k] for k in header[2:]), "wrong input multiplicity")

    keys = [labels[i] for i in range(len(labels))]
    check(keys == sorted(set(keys)), "wrong key order")
    signatures, charges, active = patterns([columns[s - 1] for s in sites], tips, keys)
    check(active == len(sites), "nondiscriminating sites")
    domains = {need: feasible(n, cut, tips, need, signatures) for need, _ in set(projections.values())}

    @cache
    def allowed(domain, i):
        return restrictions(keys, charges, domain, i)

    @cache
    def counts(projection, g):
        return distribution(n, cut, tips, projection, signatures[g])

    # The best fixed pattern is selected after comparing all single-pattern
    # reductions. Save its effect separately from the per-class minimum.
    gain, details, events = Counter(), [], []
    for (box, i), (ways, trees, hierarchy, combined) in variants.items():
        projection = projections[box]
        domain = domains[projection[0]]
        tests = allowed(domain, i)
        check(hierarchy == (tests is not None), "hierarchy status disagrees")
        if tests is None:
            continue
        limits = {}
        for g, keep in tests:
            freq = counts(projection, g)
            check(sum(freq.values()) == trees and set(freq) <= set(domain[g]), "bad cut frequencies")
            kept = sum(freq.get(m, 0) for m in keep)
            limits[g] = kept
            gain[g] += (trees - kept) * ways
            details.append([box, i + 1, g + 1, ",".join(map(str, sorted(keep))) or "-", trees, kept])
        events.append((box, i, ways, trees, combined, limits))
    focus = max(gain, key=gain.get)
    records_out = []
    for stage in ("hierarchy", "combined"):
        for method in ("full", "fixed", "minimum"):
            live, used = set(), set()
            upper = 0
            for box, i, ways, trees, combined, limits in events:
                if stage == "combined" and not combined:
                    continue
                if method == "fixed":
                    trees = limits.get(focus, trees)
                if method == "minimum":
                    trees = min(limits.values(), default=trees)
                if trees:
                    live.add(box)
                    used.add(i)
                    upper += ways * trees
            check(0 < upper <= sum(baseline[b, stage] for b in boxes), "invalid weighted upper")
            records_out.append([stage, method, focus + 1 if method == "fixed" else "-",
                                len(used), len(live), upper, ratio(upper, total)])
    out.mkdir(parents=True, exist_ok=True)
    table(out / "d6-weighted.tsv", "stage method pattern classes boxes upper fraction", records_out)
    table(out / "d6-weighted-events.tsv", "box class pattern allowed trees kept", details)
    print(f"{len(details)} restrictions, {counts.cache_info().misses} distributions, "
          f"strongest fixed pattern {focus + 1}, final fraction {records_out[-1][-1]}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("archive", "current", "cross", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    literal_checks()
    replay(args.archive, args.current / "plan-d6", args.cross, args.out)


if __name__ == "__main__":
    main()
