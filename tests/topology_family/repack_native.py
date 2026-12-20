#!/usr/bin/env python3
"""Verify the native repacking round against an independently replayed slack plan.

Run python3 -B tests/topology_family/repack_native.py R21_ARCHIVE A3_PLANS A4_PLANS
[--case d7]. Each plans directory holds plan-CASE or target-d10.
The R21 score proofs are premises. No optimizer or native executable is required.
"""

import argparse
import json
from collections import Counter
from math import prod
from pathlib import Path

from independent import dataset, hierarchy
from optimal import check
from repack import omission, unique
from residuals import soft_excess, verify, verify_slack


def integer(value, *, positive=False):
    return type(value) is int and int(positive) <= value < 1 << 64


def compare_plan(before, after, prior, regions):
    """Only the final fixed point may be extended by this discovery round."""
    for key in ("schema", "complete", "scope", "source_sha256", "observations_sha256",
                "reference_sha256", "upper", "mask_order", "leaves", "sites", "patterns",
                "binary", "constant", "certificate", "slack_rows"):
        check(before[key] == after[key], f"changed plan field {key}")
    check(before.get("conditional_upper") == after.get("conditional_upper"), "changed target")
    check(prior.keys() <= regions.keys(), "lost a prior clade")
    for mask, old in prior.items():
        current = regions[mask]
        for key in ("method", "site", "weight", "tips", "round", "omission_floor",
                    "inside_anchor", "outside_anchor", "loss"):
            check(current.get(key) == old.get(key), f"changed premise {mask:x} {key}")
    check(len(after["rounds"]) >= len(before["rounds"]), "missing premise rounds")
    for i, original in enumerate(before["rounds"]):
        for key, value in original.items():
            if key != "added" or i < len(before["rounds"]) - 1:
                check(after["rounds"][i][key] == value, f"changed round {i + 1} {key}")


def check_records(records, candidates, rows, floors, base, upper, number):
    by_site = {sites[0]: mask for mask, sites in candidates.items()}
    check(type(records) is list and len(records) <= len(candidates), "invalid repacking list")
    proved = {}
    for record in records:
        check(type(record) is dict and
              record.keys() == {"site", "round", "numerator", "denominator", "pivots", "terms"},
              "invalid native repacking fields")
        site = record["site"]
        check(integer(site, positive=True) and site in by_site, "unknown or inactive repacking site")
        mask = by_site[site]
        check(mask not in proved, "duplicate omission")
        check(integer(record["round"]) and record["round"] == number, "wrong repacking round")
        check(integer(record["pivots"]), "invalid pivot count")
        scale = record["denominator"]
        check(integer(scale, positive=True), "invalid repacking denominator")
        # Always return to the same hierarchy. Earlier entries in the list
        # cannot supply additional premises to the remaining omissions.
        value = omission(record["terms"], scale, rows, floors, base, candidates[mask])
        check(integer(record["numerator"]) and record["numerator"] == value, "wrong repacked bound")
        check(value > scale * upper, "repacked bound does not exclude the target")
        proved[mask] = (value + scale - 1) // scale
    return proved


def check_case(case, solution, original, current):
    before = json.loads((original / "RESULT.json").read_bytes(), object_pairs_hook=unique)
    after = json.loads((current / "RESULT.json").read_bytes(), object_pairs_hook=unique)
    columns, old_masks, supports, packing = verify(case, solution, original)
    names, _, masks, _, _ = dataset(solution / "witness.pb", current)
    initial = hierarchy(len(names), old_masks)
    final = hierarchy(len(names), masks)
    check(len(before["regions"]) == len(old_masks) and len(after["regions"]) == len(masks),
          "wrong number of regions")
    prior = dict(zip(old_masks, before["regions"]))
    regions = dict(zip(masks, after["regions"]))
    compare_plan(before, after, prior, regions)
    base = sum(len(set(col)) - 1 for col in columns)
    floors = [0] * (len(columns) + 1)
    for site, col in enumerate(columns, 1):
        if sum(v > 1 for v in Counter(col).values()) >= 2:
            floors[site] = soft_excess(col, initial)
    check(base + sum(floors) == before["rounds"][-1]["base"], "wrong initial lower bound")
    candidates = {m: sites for m, sites in supports.items()
                  if m not in initial and all(floors[s] == 0 for s in sites)}
    upper = before.get("conditional_upper", before["upper"])
    number = len(before["rounds"])
    proved = check_records(after["repacking"], candidates, packing[3], floors, base, upper, number)
    check(set(proved) == set(final) - set(initial), "new regions do not match exact repacking proofs")
    for mask, lower in proved.items():
        row, sites = regions[mask], candidates[mask]
        check(row["method"] == "repack" and row["round"] == number and row["site"] == sites[0] and
              row["weight"] == len(sites) and row["omission_floor"] == lower,
              "wrong repacked region metadata")
    check(len(after["rounds"]) == number + bool(proved), "unexpected extra or missing rounds")
    if proved:
        # All final masks now have independent proofs. Use them as premises
        # for the last ordinary slack pass, which must add no further clades.
        completed = dict(after, rounds=after["rounds"][-1:],
                         regions=[dict(r, method="certificate", round=0) for r in after["regions"]])
        verify_slack(completed, columns, masks, supports, packing)
    for i, summary in enumerate(after["rounds"], 1):
        check(integer(summary["repacked"]) and integer(summary["attempted"]), "invalid repacking counts")
        check(summary["repacked"] == (len(proved) if i == number else 0), "wrong proof count")
        check(summary["attempted"] == (len(candidates) if i == number else 0), "wrong candidate count")
        check(summary["added"] == sum(row["round"] == i for row in regions.values()), "wrong additions")
    for mask, children in final.items():
        check(regions[mask]["tips"] == mask.bit_count() and regions[mask]["arity"] == len(children),
              "inconsistent final hierarchy")
    arity = max(map(len, final.values()))
    count = prod(prod(range(3, 2 * len(children) - 1, 2)) for children in final.values())
    check(arity == after["max_arity"] and str(count) == after["remaining_refinements"],
          "wrong arity or refinement count")
    if case == "d7":
        path = Path(__file__).resolve().parents[2] / "publication/A3-B3/d7-repacking.json"
        previous = json.loads(path.read_bytes(), object_pairs_hook=unique)
        expected = {int(row["mask"], 16) for row in previous["certificates"]}
        check(len(proved) == 13 and set(proved) == expected, "native d7 omitted a prior exclusion")
    print(f"{case} verified {len(proved)} repackings from {len(candidates)} candidates, "
          f"{len(final) - 1} proper clades, max arity {arity}, score <= {upper}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    parser.add_argument("prior", type=Path)
    parser.add_argument("current", type=Path)
    parser.add_argument("--case", choices=("d2", "d5", "d6", "d7", "d8", "d10"))
    args = parser.parse_args()
    for case in ([args.case] if args.case else ("d7", "d8", "d10")):
        panel, prefix = ("public", "target") if case == "d10" else ("validation", "plan")
        solution = args.archive / "candidate/panels" / panel / "cold" / case / "solution"
        name = f"{prefix}-{case}"
        check_case(case, solution, args.prior / name, args.current / name)


if __name__ == "__main__":
    main()
