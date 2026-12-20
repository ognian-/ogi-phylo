#!/usr/bin/env python3
"""Reprice every binary support in the d8, d7 and d5 certificate plans.

Run python3 -B tests/topology_family/residuals.py R21_ARCHIVE CAMPAIGN.
This assumes the R21 score proofs are valid. It checks the separate inference
from their original-site coefficients to necessary clades at the witness cost.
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

    integer_rows = []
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
            # Auxiliary occurrence coordinates are distinct from original sites.
            factors, rhs = blocks[i], debit[i]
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
        elif kind == "g":
            # Rounded cuts combine the integer forms of earlier inequalities.
            combined, value = Counter(), 0
            for index, multiplier in terms:
                body, bound = integer_rows[index]
                value += multiplier * bound
                for site, coef in body.items():
                    combined[site] += multiplier * coef
            factors = {s: -(-v // i) for s, v in combined.items()}
            rhs = -(-value // i)
        else:
            raise AssertionError(f"unhandled R21 hybrid kind {kind}")

        divisor = lcm(rhs.denominator, *(v.denominator for v in factors.values()))
        integer_rows.append(({s: int(v * divisor) for s, v in factors.items()}, int(rhs * divisor)))
        mass = Fraction(row["n"], row["d"])
        denominator = lcm(denominator, (mass / divisor).denominator)
        total += mass * rhs
        for site, coef in factors.items():
            spent[site] += mass * coef

    check(total == Fraction(header["hybrid_numerator"], header["hybrid_denominator"]),
          "hybrid objective mismatch before residue correction")
    check(len(integer_rows) == header["hybrid_rows"], "hybrid row count")
    return total, denominator, spent


def reprice(rows, columns, header):
    baseline = {i: len(set(col)) - 1 for i, col in enumerate(columns, 1)}
    check(sum(baseline.values()) == header["distinct_floor"], "distinct-state floor")
    if header["proof_version"] == 2:
        # Each checked incompatible pair consumes one capacity on each site.
        used = Counter(r[key] for r in rows["pair"] for key in ("first_site", "second_site"))
        total = sum(baseline.values()) + len(rows["pair"])
        check(total == header["lower_bound"], "pair floor")
        denominator = 1
    else:
        check(header["proof_version"] == 5, "unexpected score proof version")
        total, denominator, used = hybrid(rows, columns, baseline, header)
    check(used.keys() <= baseline.keys(), "foreign site")
    prices = {s: (1 - used[s]) * denominator for s in baseline}
    check(all(0 <= v <= denominator and v.denominator == 1 for v in prices.values()),
          "invalid or inexact site price")
    check((total * denominator).denominator == 1, "inexact scaled objective")
    return int(total * denominator), denominator, prices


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
    hierarchy(len(names), masks)
    check(upper == header["upper_bound"] == header["lower_bound"], "R21 endpoints")
    check(len(names) == header["leaves"] and len(columns) == header["sites"], "basis extent")
    numerator, denominator, prices = reprice(rows, columns, header)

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
    certified = []
    for region, mask in zip(regions[:-1], masks[:-1]):
        check(region["tips"] == mask.bit_count(), "region size")
        if region["method"] == "certificate":
            check(region["round"] == 0 and mask in supports, "foreign certificate support")
            sites = supports[mask]
            check(region["site"] == sites[0] and region["weight"] == len(sites), "wrong support mask")
            certified.append(sites[0])
    check(sorted(certified) == [r["site"] for r in strict], "different certificate regions")
    print(f"{case} {numerator}/{denominator}, {len(supports)} binary supports, "
          f"{tied} ties, {len(strict)} strict exclusions")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("campaign", type=Path)
    args = parser.parse_args()
    for case in ("d8", "d7", "d5"):
        solution = args.archive / "candidate/panels/validation/cold" / case / "solution"
        verify(case, solution, args.campaign / f"plan-{case}")


if __name__ == "__main__":
    main()
