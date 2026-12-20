#!/usr/bin/env python3
"""Reprice every binary support in the R21 certificate plans.

Run python3 -B tests/topology_family/residuals.py R21_ARCHIVE CAMPAIGN [--case d7].
This assumes the R21 score proofs are valid. It checks the separate inference
from their original-site coefficients to necessary clades at the witness cost.
Plans with --slack also replay the rounds of conditional omissions.
Use --case d10 for the separate strict-improvement target in target-d10.
"""

import argparse
import json
from collections import Counter, defaultdict
from fractions import Fraction
from functools import cache
from hashlib import sha256
from math import ceil, lcm
from pathlib import Path

from independent import dataset, hierarchy, replay
from optimal import check, trees


@cache
def shape_costs(states):
    """Fitch excess on every rooted topology of the projected named tips."""
    reference, *tips = states
    floor = len(set(states)) - 1

    def fitch(tree):
        if isinstance(tree, int):
            return tips[tree], 0
        left, a = fitch(tree[0])
        right, b = fitch(tree[1])
        return (left & right) or (left | right), a + b + (not (left & right))

    result = []
    for tree in trees(len(tips)):
        mask, score = fitch(tree)
        result.append(score + (not (mask & reference)) - floor)
    return result


def shape(columns, width, terms):
    tips = [0] + [rank + 1 for _, rank in terms[:width]]
    factors = dict(terms[width:])
    costs = [shape_costs(tuple(columns[site - 1][i] for i in tips)) for site in factors]
    return factors, min(sum(a * b for a, b in zip(row, factors.values())) for row in zip(*costs))


def fraction(row):
    return Fraction(row["numerator"], row["denominator"])


def hybrid(rows, columns, baseline, header):
    """Rebuild the original-site projection and RHS of each R21 hybrid row."""
    weights = defaultdict(Counter)
    for entry in rows["weight_site"]:
        weights[entry["row"]][entry["site"]] = fraction(entry)
    excess = [fraction(row) for row in rows["weight_row"]]
    blocks = defaultdict(Counter)
    for entry in rows["structural_site"]:
        blocks[entry["block"]][entry["site"]] = 1
    debit = [row["lower"] - sum(baseline[s] for s in blocks[i])
             for i, row in enumerate(rows["structural_block"])]

    # Give each projected genotype its own negative coordinate. Incidence
    # rows and bridge rows can cancel individual coordinates in rounded cuts.
    # The receipt orders the reference after all named tips.
    size = len(columns[0])

    @cache
    def representatives(block):
        check(0 <= block < len(debit), "foreign incidence block")
        first = {}
        labels = []
        for tip in range(size):
            genotype = tuple(columns[s - 1][(tip + 1) % size] for s in blocks[block])
            labels.append(first.setdefault(genotype, tip))
        check(len(first) == rows["structural_block"][block]["distinct"], "wrong genotype count")
        return labels

    def incidence(terms, lower):
        bits = {label: 1 << k for k, label in enumerate(terms)}
        owners = {b for b, t in terms}
        check(len(bits) == len(terms) and len(owners) >= 2, "invalid incidence labels")
        for b, t in terms:
            check(0 <= t < size and representatives(b)[t] == t, "invalid genotype representative")
        # Keep distinct observed tuples covered at every block. The number
        # of binary dependencies supplies the row's maximum valid debit.
        vectors = {sum(bits.get((b, representatives(b)[t]), 0) for b in owners) for t in range(size)}
        vectors = {v for v in vectors if v.bit_count() == len(owners)}
        pivots = {}
        for v in vectors:
            while v:
                index = v.bit_length()
                if index not in pivots:
                    pivots[index] = v
                    break
                v ^= pivots[index]
        check(0 < lower <= len(vectors) - len(pivots), "invalid incidence debit")
        return {-1 - b * size - t: 1 for b, t in terms}

    integer_rows, selected = [], []
    total = sum(baseline.values())
    denominator = 1
    spent = Counter()
    for row in rows["hybrid"]:
        check(row["ordinal"] == len(integer_rows), "unexpected hybrid order")
        kind, i = row["kind"], row["index"]
        terms = [tuple(map(int, item.split(":"))) for item in row.get("terms", "").split(",") if item]
        if kind == "w":
            factors, rhs = weights[i], excess[i]
        elif kind == "b":
            factors, rhs = dict(blocks[i]), debit[i]
            factors.update({-1 - i * size - t: -1 for t in representatives(i)})
        elif kind == "m":
            factors, rhs = incidence(terms, i), i
        elif kind == "c":
            clause = rows["structural_clause"][i]
            check(clause["left_debit"] == clause["right_debit"] == 1, "nonunit R21 clause")
            a, b = clause["left"], clause["right"]
            factors, rhs = blocks[a] + blocks[b], 1 + debit[a] + debit[b]
        elif kind == "q":
            factors, rhs = shape(columns, i, terms)
        elif kind == "r":
            ((a, b),) = terms
            factors, rhs = weights[a] + weights[b], i + excess[a] + excess[b]
        elif kind == "t":
            (a, b), (shared, c) = terms
            check(shared == a and 0 <= a < b < c < len(excess), "invalid triple projection")
            factors = weights[a] + weights[b] + weights[c]
            rhs = i + excess[a] + excess[b] + excess[c]
        elif kind == "g":
            # Rounded cuts combine the integer forms of earlier inequalities.
            combined, value = Counter(), 0
            for index, multiplier in terms:
                body, bound = integer_rows[index]
                value += multiplier * bound
                for site, coef in body.items():
                    combined[site] += multiplier * coef
            factors = {s: -(-v // i) for s, v in combined.items() if -(-v // i)}
            rhs = -(-value // i)
        else:
            raise AssertionError(f"unhandled R21 hybrid kind {kind}")

        divisor = lcm(rhs.denominator, *(v.denominator for v in factors.values()))
        integer_rows.append(({s: int(v * divisor) for s, v in factors.items()}, int(rhs * divisor)))
        mass = Fraction(row["n"], row["d"])
        if mass and all(s > 0 and v >= 0 for s, v in factors.items()):
            selected.append((*integer_rows[-1], mass / divisor))
        denominator = lcm(denominator, (mass / divisor).denominator)
        total += mass * rhs
        for site, coef in factors.items():
            if site > 0:
                spent[site] += mass * coef

    check(total == Fraction(header["hybrid_numerator"], header["hybrid_denominator"]),
          "hybrid objective mismatch before residue correction")
    check(len(integer_rows) == header["hybrid_rows"], "hybrid row count")
    return total, denominator, spent, [(a, b, int(p * denominator)) for a, b, p in selected]


def reprice(rows, columns, header):
    baseline = {i: len(set(col)) - 1 for i, col in enumerate(columns, 1)}
    check(sum(baseline.values()) == header["distinct_floor"], "distinct-state floor")
    if header["proof_version"] == 2:
        # Each checked incompatible pair consumes one capacity on each site.
        used = Counter(r[key] for r in rows["pair"] for key in ("first_site", "second_site"))
        total = sum(baseline.values()) + len(rows["pair"])
        check(total == header["lower_bound"], "pair floor")
        denominator = 1
        selected = []
    else:
        check(header["proof_version"] == 5, "unexpected score proof version")
        total, denominator, used, selected = hybrid(rows, columns, baseline, header)
    check(used.keys() <= baseline.keys(), "foreign site")
    prices = {s: (1 - used[s]) * denominator for s in baseline}
    check(all(0 <= v <= denominator and v.denominator == 1 for v in prices.values()),
          "invalid or inexact site price")
    check((total * denominator).denominator == 1, "inexact scaled objective")
    return int(total * denominator), denominator, {s: int(v) for s, v in prices.items()}, selected


def soft_excess(column, parts):
    """Unrestricted binary refinements of every polytomy at just this site."""
    best_states = {1 << i: allele for i, allele in enumerate(column[1:])}
    changes = 0
    for mask, children in parts.items():
        states = [best_states[m] for m in children]
        # A palette of k states needs k-1 changes to connect. Each child
        # incurs one more iff all of its minimizing states miss the palette.
        # Every state in any minimizing palette can be placed at the root.
        optimum, allowed = len(children) + 1, 0
        available = 0
        for state in states:
            available |= state
        palette = available
        while palette:
            score = palette.bit_count() - 1 + sum(not (palette & s) for s in states)
            if score < optimum:
                optimum, allowed = score, palette
            elif score == optimum:
                allowed |= palette
            palette = (palette - 1) & available
        changes += optimum
        best_states[mask] = allowed
    full = (1 << (len(column) - 1)) - 1
    return changes + (not (best_states[full] & column[0])) - (len(set(column)) - 1)


def pair_bound(active, omitted):
    """The ordinary d5 admissions need only disjoint crossing pairs."""
    remaining = {m: weight for m, weight in active.items() if m != omitted}
    cost = active[omitted]
    for a in remaining:
        for b in remaining:
            if a & b and a & ~b and b & ~a:
                # The two binary supports cannot both be present.
                debit = min(remaining[a], remaining[b])
                remaining[a] -= debit
                remaining[b] -= debit
                cost += debit
    return cost


def check_exchange(mask, region, parts, informative, leaves):
    """The tested exchanges have zero loss, independent of the anchor choice."""
    whole = (1 << (leaves + 1)) - 1
    parent = min(m for m in parts if mask & m == mask)
    units = parts[parent] + [whole ^ parent]  # The exterior includes the UA.
    check(sum(u for u in units if u & mask) == mask, "exchange crosses an earlier clade")
    representatives = {leaves if u & (1 << leaves) else (u & -u).bit_length() - 1 for u in units}
    for key, inside in (("inside_anchor", True), ("outside_anchor", False)):
        rank = region[key]
        check(type(rank) is int and rank in representatives and bool(mask & (1 << rank)) == inside,
              "invalid exchange anchor")
    check(region["loss"] == 0 < region["weight"], "expected a strict zero-loss exchange")
    # One side of every informative site must be constant. That side can
    # be copied from its retained anchor without adding any changes.
    for col in informative.values():
        left, right = set(), {col[0]}
        for i, state in enumerate(col[1:]):
            (left if mask & (1 << i) else right).add(state)
        check(min(len(left), len(right)) == 1, "exchange loss may be positive")


def verify_slack(report, columns, masks, supports, packing):
    numerator, denominator, prices, selected = packing
    check(report["slack_rows"] == len(selected), "wrong number of selected rows")
    upper = report.get("conditional_upper", report["upper"])
    regions = dict(zip(masks[:-1], report["regions"][:-1]))
    known = {m for m, r in regions.items() if r["method"] == "certificate"}
    known.add(masks[-1])
    informative = {s: col for s, col in enumerate(columns, 1)
                   if sum(v > 1 for v in Counter(col).values()) >= 2}
    distinct = sum(len(set(col)) - 1 for col in columns)
    count = 0
    for number, summary in enumerate(report["rounds"], 1):
        parts = hierarchy(report["leaves"], sorted(known))
        check(max(map(len, parts.values())) == summary["max_arity"], "wrong round arity")
        floors = [0] * (len(columns) + 1)
        for site, col in informative.items():
            floors[site] = soft_excess(col, parts)
        check(distinct + sum(floors) == summary["base"], "wrong hierarchy floor")
        base = sum(prices[s] * floors[s] for s in informative)

        def credit(omitted=()):
            # Update site prices and all affected row slacks together.
            adjusted = floors.copy()
            for site in omitted:
                check(floors[site] == 0, "inactive omission candidate")
                adjusted[site] = 1
            value = base + sum(prices[s] for s in omitted)
            for coefficients, rhs, mass in selected:
                lhs = sum(v * adjusted[s] for s, v in coefficients.items())
                value += mass * max(0, lhs - rhs)
            return value

        check(credit() == summary["credit"] and numerator + summary["credit"] <= upper * denominator,
              "incorrect unconditioned credit")
        added = {m: r for m, r in regions.items() if r["round"] == number}
        check(len(added) == summary["added"], "wrong number of additions")
        active = {m: len(sites) for m, sites in supports.items()
                  if m not in known and not floors[sites[0]]}
        for mask, region in added.items():
            check(mask in active and region["method"] in ("slack", "omission", "exchange"),
                  "unsupported premise for a subsequent round")
            check(region["site"] == supports[mask][0] and region["weight"] == active[mask],
                  "conditional support mismatch")
            if region["method"] == "omission":
                lower = summary["base"] + pair_bound(active, mask)
                check(upper < region["omission_floor"] <= lower, "unproved ordinary omission")
            if region["method"] == "exchange":
                check_exchange(mask, region, parts, informative, report["leaves"])
        attempted, proved = 0, {}
        for mask in active:
            # The ordinary conflict-cover test precedes the slack pass.
            if mask in added and added[mask]["method"] == "omission":
                continue
            attempted += 1
            lower = ceil(Fraction(numerator + credit(supports[mask]), denominator))
            if lower > upper:
                proved[mask] = lower
        claimed = {m: r["omission_floor"] for m, r in added.items() if r["method"] == "slack"}
        check(attempted == summary["priced"] and proved == claimed, f"wrong slack round {number}")
        count += len(proved)
        known.update(added)
    check(known == set(masks) and not report["rounds"][-1]["added"], "incomplete slack rounds")
    return count


def verify(case, solution, plan):
    witness = solution / "witness.pb"
    proof = (solution / "certificate/proof.txt").read_bytes()
    header, groups = replay.receipt(proof.decode())
    rows = {k.removeprefix("topology_certify_"): v for k, v in groups.items()}
    report = json.loads((plan / "RESULT.json").read_bytes())
    check(report["schema"] == "larch3.topology-plan.v1" and report["complete"], case)
    check(witness.read_bytes() == (solution / "certificate/source.pb").read_bytes(), "witness differs")
    check(report["source_sha256"] == sha256(witness.read_bytes()).hexdigest(), "witness digest")
    graph = replay.native(witness)
    replay.parse_tree(graph, source_digest=header["source_sha256"], literal=True)
    names, columns, masks, upper, identity = dataset(witness, plan)
    check(identity == (header["reference_sha256"], header["observations_sha256"]), "foreign proof")
    parts = hierarchy(len(names), masks)
    check(max(map(len, parts.values())) == report["max_arity"], "wrong final arity")
    check(upper == header["upper_bound"], "R21 witness cost")
    if "conditional_upper" in report:
        check(report["scope"] == "necessary_clades_if_strict_improvement_exists" and
              report["conditional_upper"] == upper - 1 == header["lower_bound"] and "slack_rows" in report,
              "unexpected improvement target")
    else:
        check(upper == header["lower_bound"], "R21 optimum")
    check(len(names) == header["leaves"] and len(columns) == header["sites"], "basis extent")
    packing = reprice(rows, columns, header)
    numerator, denominator, prices, _ = packing

    supports = defaultdict(list)
    for site, col in enumerate(columns, 1):
        if len(set(col)) == 2:
            mask = sum(1 << i for i, state in enumerate(col[1:]) if state != col[0])
            if 1 < mask.bit_count() < len(names):
                supports[mask].append(site)
    strict, tied = [], 0
    for sites in supports.values():
        residual = sum(prices[s] for s in sites)
        omission = ceil(Fraction(numerator + residual, denominator))
        tied += omission == upper
        if omission > upper:
            strict.append(dict(site=sites[0], weight=len(sites), residual=int(residual),
                               omission_floor=omission))
    expected = dict(proof_sha256=sha256(proof).hexdigest(), lower=header["lower_bound"],
                    numerator=numerator, denominator=denominator, binary=len(supports),
                    ties_at_upper=tied, forced=len(strict), exclusions=strict)
    for key, value in expected.items():
        check(report["certificate"][key] == value, f"{case} certificate {key} mismatch")

    regions = report["regions"]
    check(len(regions) == len(masks) and regions[-1]["method"] == "root", "region count or root")
    check(all(r["arity"] == len(parts[m]) for r, m in zip(regions, masks)), "wrong region arity")
    certified = []
    for region, mask in zip(regions[:-1], masks[:-1]):
        check(region["tips"] == mask.bit_count(), "region size")
        if region["method"] == "certificate":
            check(region["round"] == 0 and mask in supports, "foreign certificate support")
            sites = supports[mask]
            check(region["site"] == sites[0] and region["weight"] == len(sites), "wrong support mask")
            certified.append(sites[0])
    check(sorted(certified) == [r["site"] for r in strict], "different certificate regions")
    slack = ""
    if "slack_rows" in report:
        count = verify_slack(report, columns, masks, supports, packing)
        slack = f", {count} slack exclusions"
        if "conditional_upper" in report:
            exchanges = sum(r["method"] == "exchange" for r in regions)
            slack += (f", {exchanges} exchanges, {len(masks) - 1} clades conditional on "
                      f"score <= {report['conditional_upper']}, max arity {report['max_arity']}")
    else:
        check(all(r["method"] != "slack" for r in regions), "missing row metadata")
    print(f"{case} {numerator}/{denominator}, {len(supports)} binary supports, "
          f"{tied} ties, {len(strict)} strict exclusions{slack}")
    return columns, masks, supports, packing


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("campaign", type=Path)
    parser.add_argument("--case", choices=("d2", "d5", "d6", "d7", "d8", "d10"))
    args = parser.parse_args()
    for case in ([args.case] if args.case else ("d8", "d7", "d5")):
        panel, prefix = ("public", "target") if case == "d10" else ("validation", "plan")
        solution = args.archive / "candidate/panels" / panel / "cold" / case / "solution"
        verify(case, solution, args.campaign / f"{prefix}-{case}")


if __name__ == "__main__":
    main()
