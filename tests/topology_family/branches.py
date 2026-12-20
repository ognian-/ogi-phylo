#!/usr/bin/env python3
"""Audit the A3 certification experiment after native receipt and branch replay.

Run python3 -B tests/topology_family/branches.py RUN R21_ARCHIVE.
RUN is the certify directory produced by benchmark-a3-certify.sh. The d8 DAG
comes from publication/A2-B2. With the accompanying baseline directory it
checks every d7 optimum and both symbolic d5 families against the decisions.

The native verifier establishes the original packing and branch credits.
Here we check the arithmetic, exact answer counts, closed topology mass
and compatibility of exclusions with the available families of optima.
"""

import argparse
import csv
import json
from collections import Counter
from functools import cache
from itertools import combinations
from math import prod
from pathlib import Path

from independent import dataset, hierarchy
from optimal import check


D8 = Path(__file__).resolve().parents[2] / "publication/A2-B2/d8-dag.json"
POLICIES = [prefix + name for prefix in ("", "screened-")
            for name in ("lexical", "marginal", "conditional")]


def optimum_boxes(dag, probes, required):
    """Propagate the answer bits and the clades common to every derivation."""
    bits = {mask: 1 << i for i, mask in enumerate(probes)}
    masks, common, counts = [], [], []
    for i, row in enumerate(dag["nodes"]):
        if i < len(dag["mask_order"]):
            check(row["taxon"] == dag["mask_order"][i], "different optimal tip order")
            mask, shared, histogram = 1 << i, set(), Counter({0: 1})
        else:
            mask, shared, histogram = None, None, Counter()
            for a, b in row["choices"]:
                check(0 <= a < i and 0 <= b < i and not masks[a] & masks[b], "invalid optimal split")
                union = masks[a] | masks[b]
                check(mask is None or union == mask, "alternatives have different masks")
                mask = union
                forced = common[a] | common[b] | {mask}
                shared = forced if shared is None else shared & forced
                for x, left in counts[a].items():
                    for y, right in counts[b].items():
                        histogram[x | y | bits.get(mask, 0)] += left * right
            check(histogram, "empty optimal node")
        masks.append(mask)
        common.append(shared)
        counts.append(histogram)
    root = dag["root"]
    check(required <= common[root], "an optimum omits a compulsory support")
    check(sum(counts[root].values()) == int(dag["represented_trees"]), "optimal count mismatch")
    return counts[root]


def audit(run, archive, tag):
    folder = run / tag
    result = json.loads((folder / "RESULT.json").read_text())
    panel = "public" if tag == "d10" else "validation"
    witness = archive / "candidate/panels" / panel / "cold" / tag / "solution/witness.pb"
    names, columns, _, upper, identity = dataset(witness, folder)
    n = len(names)
    cert = result["certificate"]
    target = upper - (cert["lower"] < upper)
    required = set()
    for exclusion in cert["exclusions"]:
        site = columns[exclusion["site"] - 1]
        check(len(set(site)) == 2 and exclusion["omission_floor"] > upper, "invalid exclusion")
        required.add(sum(1 << i for i, x in enumerate(site[1:]) if x != site[0]))
    check(len(required) == cert["forced"], "duplicate exclusions")
    full = (1 << n) - 1
    regions = hierarchy(n, sorted(required) + [full])
    candidates = {a | b for parts in regions.values() if len(parts) > 2
                  for a, b in combinations(parts, 2)}

    @cache
    def resolutions(extra):
        # For each positive conjunction rebuild all regions directly.
        # This allows arbitrary nested requirements, even across probes.
        free = {1 << i for i in range(n)}
        count = 1
        for mask in sorted(required | extra | {full}):
            blocks = [v for v in free if v & mask]
            if sum(blocks) != mask:
                return 0
            count *= prod(range(3, 2 * len(blocks) - 2, 2))
            free.difference_update(blocks)
            free.add(mask)
        return count

    dag = None
    classes = []
    d5 = run.parent / "baseline/d5"
    if tag == "d5" and d5.is_dir():
        symbolic = json.loads((d5 / "RESULT.json").read_text())
        check(symbolic["mask_order"] == names and symbolic["all_resolved"], "unresolved d5 family")
        check((symbolic["reference_sha256"], symbolic["observations_sha256"]) == identity,
              "foreign symbolic identity")
        lines = [line.split() for line in (d5 / "hierarchy.tsv").read_text().splitlines()]
        for i, block in enumerate(symbolic["covers"]):
            clades = frozenset(int(m, 16) for k, m in lines if int(k) == i)
            check(required <= clades and resolutions(clades) == int(block["represented_trees"]),
                  "wrong symbolic branch")
            check(all(resolutions(clades | old) == 0 for old in classes), "overlapping d5 families")
            classes.append(clades)
    d7 = run.parent / "baseline/d7/dag.json"
    if tag == "d8" or (tag == "d7" and d7.exists()):
        dag = json.loads((D8 if tag == "d8" else d7).read_text())
        check(dag["mask_order"] == names and dag["minimum_changes"] == upper, "foreign optimal DAG")
        check((dag["reference_sha256"], dag["observations_sha256"]) == identity, "foreign DAG identity")

    with (folder / "branches.tsv").open() as stream:
        rows = list(csv.DictReader(stream, delimiter="\t"))
    check({r["policy"] for r in rows} == set(POLICIES), "missing or unknown policy")
    cells = 0
    for policy in POLICIES:
        *boxes, summary = [r for r in rows if r["policy"] == policy]
        check(summary["record"] == "summary" and boxes, "missing branch summary or cells")
        probes = [int(x, 16) for x in summary["probes"].split(",") if x]
        check(len(set(probes)) == len(probes) and set(probes) <= candidates, "bad probe mask")
        offered = int(summary["candidates"])
        check(0 <= offered <= len(candidates), "bad shortlist size")
        if not policy.startswith("screened-"):
            check(offered == len(candidates), "bad unfiltered candidate count")
        check(len(probes) == min(offered, result["probes"]), "bad probe budget")
        optima = optimum_boxes(dag, probes, required) if dag else {}
        if classes:
            exact = [sum(resolutions(group | frozenset(p for i, p in enumerate(probes) if s >> i & 1))
                         for group in classes) for s in range(1 << len(probes))]
            for i in range(len(probes)):
                for s in range(len(exact)):
                    if not s >> i & 1:
                        exact[s] -= exact[s | (1 << i)]
            check(min(exact) >= 0 and sum(exact) == int(symbolic["represented_trees"]),
                  "d5 partition disagrees with global count")
            optima = {s: count for s, count in enumerate(exact) if count}
        observed = {}
        closed = spent = 0
        for row in boxes:
            check(row["record"] == "box" and row["probes"] == summary["probes"], "mixed probe list")
            check(int(row["depth"]) == len(probes) and int(row["target"]) == target, "different task")
            answer = int(row["answers_or_boxes"])
            check(0 <= answer < 1 << len(probes) and answer not in observed, "invalid answer")
            amount = observed[answer] = int(row["trees"])
            check(amount > 0, "empty branch")
            numerator = cert["numerator"] + int(row["residual_credit"]) + int(row["row_credit"])
            lower = max(cert["lower"], -(-numerator // cert["denominator"]))
            check(lower == int(row["lower"]), "wrong rounding or branch lower bound")
            check(int(row["closed_trees"]) == amount * (lower > target), "wrong exclusion")
            if answer in optima:
                check(lower <= upper and optima[answer] <= amount, "excluded or missing optimum")
            closed += int(row["closed_trees"])
            spent += int(row["certify_work"])
        check(optima.keys() <= observed.keys(), "missing optimal answers")
        # Superset sums uniquely determine every exact box by subset inversion.
        for pattern in range(1 << len(probes)):
            selected = frozenset(p for i, p in enumerate(probes) if pattern >> i & 1)
            actual = sum(v for k, v in observed.items() if k & pattern == pattern)
            check(actual == resolutions(selected), f"{tag} {policy} wrong count at {pattern}")
        check(len(boxes) == int(summary["answers_or_boxes"]), "wrong number of boxes")
        check(sum(observed.values()) == int(summary["trees"]), "wrong domain size")
        check(closed == int(summary["closed_trees"]) and spent == int(summary["certify_work"]),
              "wrong closed mass or work")
        check(min(int(r["lower"]) for r in boxes) == int(summary["lower"]), "wrong summary bound")
        cells += len(boxes)
    print(tag, "boxes", cells, "optima checked", sum(optima.values()))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("run", type=Path)
    parser.add_argument("r21_archive", type=Path)
    args = parser.parse_args()
    for case in ("d10", "d5", "d7", "d8"):
        audit(args.run.resolve(), args.r21_archive, case)
