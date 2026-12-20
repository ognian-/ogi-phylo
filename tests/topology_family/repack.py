#!/usr/bin/env python3
"""Verify thirteen further compulsory d7 clades using exact row repacking.

Run python3 -B tests/topology_family/repack.py R21_ARCHIVE PLAN_D7 PROOF_JSON.
The R21 score proof is a premise. The checker replays the 51-clade plan
and uses the same initial hierarchy for each of the thirteen omissions.
No numerical optimizer is involved in verification.
"""

import argparse
import json
from collections import Counter
from hashlib import sha256
from pathlib import Path

from independent import hierarchy
from optimal import check
from residuals import soft_excess, verify


def problem(archive, plan):
    solution = archive / "candidate/panels/validation/cold/d7/solution"
    columns, masks, supports, packing = verify("d7", solution, plan)
    report = json.loads((plan / "RESULT.json").read_bytes())
    check("slack_rows" in report and len(masks) == 52 and report["upper"] == 4247,
          "expected the d7 slack plan with 51 proper clades")
    parts = hierarchy(report["leaves"], masks)
    # Row numbers are zero-based in the ordered list of positive-mass
    # original-site inequalities independently rebuilt from the score proof.
    selected = packing[3]
    pins = dict(schema="larch3.d7-repacking.v1", proof_sha256=report["certificate"]["proof_sha256"],
                hierarchy_sha256=sha256((plan / "hierarchy.tsv").read_bytes()).hexdigest(),
                rows=len(selected), upper=report["upper"])
    floors = [0] * (len(columns) + 1)
    base = 0
    for site, col in enumerate(columns, 1):
        base += len(set(col)) - 1
        if sum(v > 1 for v in Counter(col).values()) >= 2:
            floors[site] = soft_excess(col, parts)
    candidates = {m: sites for m, sites in supports.items()
                  if m not in parts and all(floors[s] == 0 for s in sites)}
    return pins, masks, candidates, floors, base, selected


def omission(terms, scale, rows, floors, base, sites):
    """Prove a lower numerator at the given scale after shifting x = L + z."""
    lower = floors.copy()
    for site in sites:
        lower[site] = 1
    numerator = (base + sum(lower)) * scale
    spent = Counter()
    last = -1
    check(type(terms) is list and 0 < len(terms) <= len(rows), "invalid multiplier list")
    for term in terms:
        check(type(term) is list and len(term) == 2, "expected a row and a mass")
        index, mass = term
        check(type(index) is int and last < index < len(rows), "foreign, repeated or unsorted row")
        check(type(mass) is int and 0 < mass <= scale, "invalid multiplier")
        last = index
        factors, rhs, _ = rows[index]
        # A*z >= b - A*L. Each site has one unit of objective capacity.
        # The new packing replaces all prior terms, including residue credit.
        for site, coefficient in factors.items():
            check(1 <= site < len(lower) and coefficient >= 0, "invalid original-site coefficient")
            spent[site] += mass * coefficient
            check(spent[site] <= scale, f"overdrawn site {site}")
            rhs -= coefficient * lower[site]
        check(rhs > 0, "redundant shifted row")
        numerator += mass * rhs
    return numerator


def unique(pairs):
    record = dict(pairs)
    check(len(record) == len(pairs), "repeated JSON key")
    return record


def replay(proof, pins, masks, candidates, floors, base, rows):
    check(type(proof) is dict and proof.keys() == pins.keys() | {"scale", "certificates"},
          "unexpected repacking fields")
    for key, value in pins.items():
        check(type(proof[key]) is type(value) and proof[key] == value, f"incorrect {key}")
    scale, records = proof["scale"], proof["certificates"]
    check(type(scale) is int and scale > 0, "expected a positive integer scale")
    check(type(records) is list and len(records) == 13, "expected thirteen certificates")
    leaves = masks[-1].bit_count()
    width = (leaves + 3) // 4
    extra = []
    for record in records:
        check(type(record) is dict and record.keys() == {"mask", "site", "numerator", "terms"},
              "unexpected omission fields")
        text = record["mask"]
        check(type(text) is str and len(text) == width and all(c in "0123456789abcdef" for c in text),
              "invalid fixed-width lowercase hex mask")
        mask = int(text, 16)
        check(mask in candidates and (not extra or extra[-1] < mask),
              "foreign, repeated or unsorted candidate mask")
        sites = candidates[mask]
        check(type(record["site"]) is int and record["site"] == sites[0], "wrong representative site")
        value = omission(record["terms"], scale, rows, floors, base, sites)
        check(type(record["numerator"]) is int and value == record["numerator"], "incorrect bound")
        check(value > pins["upper"] * scale, f"omission of {text} remains possible")
        extra.append(mask)
    parts = hierarchy(leaves, sorted(masks + extra))
    arity = max(map(len, parts.values()))
    check(len(parts) == 65 and arity == 7, "unexpected final hierarchy")
    return extra, arity


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("plan", type=Path)
    parser.add_argument("proof", type=Path)
    args = parser.parse_args()
    proof = json.loads(args.proof.read_bytes(), object_pairs_hook=unique)
    extra, arity = replay(proof, *problem(args.archive, args.plan))
    print(f"d7 verified {len(extra)} additional strict exclusions, 64 proper clades, max arity {arity}")


if __name__ == "__main__":
    main()
